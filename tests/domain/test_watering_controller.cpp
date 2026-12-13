#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "fakes/fake_clock.hpp"
#include "mocks/bsp_mocks.hpp"
#include "mutex.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "telemetry_store.hpp"
#include "watering_controller.hpp"

namespace {

using ::testing::_;
using ::testing::DoAll;
using ::testing::InSequence;
using ::testing::Invoke;
using ::testing::Return;
using ::testing::SaveArg;

class WateringControllerTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(settings_mutex_.init());
        ASSERT_TRUE(telemetry_mutex_.init());

        EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));
        settings_.load(100u); // default calib: min=1400 (100%), max=4065 (0%), watering_time=3s

        // Healthy battery by default (3.95 V)
        ON_CALL(battery_adc_, readVoltageCentiV()).WillByDefault(Return(395u));
        ON_CALL(battery_adc_, voltageToPercent(_)).WillByDefault(Return(72u));
        ON_CALL(power_, rtcCounter()).WillByDefault(Return(5000u));
    }

    ::testing::NiceMock<test_mocks::MockFlashStorage> flash_{};
    ::testing::NiceMock<test_mocks::MockSoilAdc> soil_adc_{};
    ::testing::NiceMock<test_mocks::MockBatteryAdc> battery_adc_{};
    ::testing::StrictMock<test_mocks::MockPumpActuator> pump_{};
    ::testing::NiceMock<test_mocks::MockPowerControl> power_{};

    rtos::Mutex settings_mutex_{};
    rtos::Mutex telemetry_mutex_{};
    domain::SettingsStore settings_{flash_, settings_mutex_};
    domain::TelemetryStore telemetry_{telemetry_mutex_};
    test_fakes::FakeClock clock_{1000u};
    domain::SensorService sensors_{nullptr, nullptr, soil_adc_, battery_adc_, settings_, telemetry_, clock_};
    domain::WateringController controller_{pump_, sensors_, settings_, telemetry_, power_, clock_};
};

TEST_F(WateringControllerTest, StopsAfterSingleAttemptWhenTargetMoistureReached) {
    // Initial dry valid reading (3500 -> ~21%), then wet reading (1400 -> 100%)
    EXPECT_CALL(soil_adc_, readRawFiltered())
        .WillOnce(Return(3500u))
        .WillRepeatedly(Return(1400u));

    domain::WateringPhase phase_at_start = domain::WateringPhase::Idle;
    {
        InSequence seq;
        EXPECT_CALL(pump_, softStart()).WillOnce(Invoke([&]() {
            phase_at_start = controller_.phase();
        }));
        EXPECT_CALL(pump_, stop());
    }
    EXPECT_CALL(power_, rtcCounter()).WillRepeatedly(Return(8888u));
    EXPECT_CALL(flash_, save(_)).WillOnce(Return(true));

    controller_.runProcedure();

    EXPECT_EQ(phase_at_start, domain::WateringPhase::Pumping);
    EXPECT_EQ(controller_.phase(), domain::WateringPhase::Idle);
    EXPECT_EQ(controller_.fault(), domain::WateringFault::None);
    EXPECT_EQ(settings_.get().last_watering_rtc, 8888u);
    EXPECT_GE(clock_.totalDelayMs(), 13000u);
}

TEST_F(WateringControllerTest, RunsAllMaxAttemptsWhenMoistureSteadilyIncreasesBelowTarget) {
    // Soil moisture increases >3% each attempt:
    //  pre-check: 3800 (~10%)
    //  attempt 1 -> 3300 (~28%), attempt 2 -> 2800 (~47%), attempt 3 -> 2300 (~66%)
    uint8_t pump_count = 0u;
    ON_CALL(soil_adc_, readRawFiltered()).WillByDefault(Invoke([&]() -> uint16_t {
        if (pump_count == 0u) { return 3800u; }
        if (pump_count == 1u) { return 3300u; }
        if (pump_count == 2u) { return 2800u; }
        return 2300u;
    }));

    EXPECT_CALL(pump_, softStart())
        .Times(domain::WateringController::kMaxAttempts)
        .WillRepeatedly(Invoke([&]() { ++pump_count; }));
    EXPECT_CALL(pump_, stop()).Times(domain::WateringController::kMaxAttempts);

    domain::ports::PersistedRecord saved{};
    EXPECT_CALL(power_, rtcCounter()).WillRepeatedly(Return(9999u));
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));

    controller_.runProcedure();

    EXPECT_EQ(controller_.fault(), domain::WateringFault::None);
    EXPECT_EQ(controller_.phase(), domain::WateringPhase::Idle);
    EXPECT_EQ(saved.last_watering_rtc, 9999u);
}

TEST_F(WateringControllerTest, DetectsDryRunEmptyTankAfterTwoIneffectiveAttempts) {
    // Soil stays stuck at 3600 (~17%) despite pumping -> must stop after 2 dry attempts
    ON_CALL(soil_adc_, readRawFiltered()).WillByDefault(Return(3600u));

    EXPECT_CALL(pump_, softStart()).Times(domain::WateringController::kMaxDryAttempts);
    EXPECT_CALL(pump_, stop()).Times(domain::WateringController::kMaxDryAttempts);
    EXPECT_CALL(flash_, save(_)).Times(0);

    controller_.runProcedure();

    EXPECT_EQ(controller_.fault(), domain::WateringFault::DryRunNoWater);
    EXPECT_FALSE(controller_.canStartWatering());

    // Subsequent call must NOT run pump while fault is latched
    controller_.runProcedure();
}

TEST_F(WateringControllerTest, BlocksPumpOnDisconnectedOrShortedSoilProbe) {
    // Disconnected probe -> raw 4095 (> kMaxValidSoilRaw)
    EXPECT_CALL(soil_adc_, readRawFiltered()).WillOnce(Return(4095u));
    EXPECT_CALL(pump_, softStart()).Times(0);
    EXPECT_CALL(pump_, stop()).Times(0);

    controller_.runProcedure();
    EXPECT_EQ(controller_.fault(), domain::WateringFault::SensorOutOfRange);

    // Clear and test shorted probe -> raw 10 (< kMinValidSoilRaw)
    controller_.clearFault();
    EXPECT_EQ(controller_.fault(), domain::WateringFault::None);

    EXPECT_CALL(soil_adc_, readRawFiltered()).WillOnce(Return(10u));
    controller_.runProcedure();
    EXPECT_EQ(controller_.fault(), domain::WateringFault::SensorOutOfRange);
}

TEST_F(WateringControllerTest, BlocksPumpOnLowBatteryAndAutoRecoversAfterCharging) {
    // Battery at 3.40 V (< 3.45 V threshold)
    ON_CALL(battery_adc_, readVoltageCentiV()).WillByDefault(Return(340u));
    EXPECT_CALL(pump_, softStart()).Times(0);
    EXPECT_CALL(pump_, stop()).Times(0);

    controller_.runProcedure();
    EXPECT_TRUE(controller_.isLowBattery());
    EXPECT_EQ(controller_.fault(), domain::WateringFault::LowBattery);
    EXPECT_FALSE(controller_.canStartWatering());

    // 3.50 V is still inside hysteresis band (< 3.55 V) -> remains locked out
    controller_.evaluateBatteryState(350u);
    EXPECT_TRUE(controller_.isLowBattery());
    EXPECT_EQ(controller_.fault(), domain::WateringFault::LowBattery);

    // Charging reaches 3.60 V (>= 3.55 V) -> auto-clears LowBattery lockout
    controller_.evaluateBatteryState(360u);
    EXPECT_FALSE(controller_.isLowBattery());
    EXPECT_EQ(controller_.fault(), domain::WateringFault::None);
    EXPECT_TRUE(controller_.canStartWatering());
}

TEST_F(WateringControllerTest, EnforcesCooldownBetweenCompletedWateringCycles) {
    uint32_t rtc_now = 10000u;
    ON_CALL(power_, rtcCounter()).WillByDefault(Invoke([&]() { return rtc_now; }));
    EXPECT_CALL(soil_adc_, readRawFiltered())
        .WillOnce(Return(3500u))
        .WillRepeatedly(Return(1400u));
    EXPECT_CALL(flash_, save(_)).WillOnce(Return(true));

    // First cycle succeeds
    EXPECT_CALL(pump_, softStart()).Times(1);
    EXPECT_CALL(pump_, stop()).Times(1);
    controller_.runProcedure();

    // 10 minutes later -> still in 30-min cooldown -> pump must NOT start
    rtc_now += 600u;
    EXPECT_TRUE(controller_.isCooldownActive(rtc_now));
    EXPECT_FALSE(controller_.canStartWatering());
    controller_.runProcedure();

    // 31 minutes later -> cooldown expired -> watering permitted again
    rtc_now += 1300u;
    EXPECT_FALSE(controller_.isCooldownActive(rtc_now));
    EXPECT_TRUE(controller_.canStartWatering());
}

} // namespace
