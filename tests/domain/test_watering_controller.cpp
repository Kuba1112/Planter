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
        settings_.load(100u); // default calib: min=1400, max=4065, watering_time=3s
    }

    ::testing::NiceMock<test_mocks::MockFlashStorage> flash_{};
    ::testing::NiceMock<test_mocks::MockSoilAdc> soil_adc_{};
    ::testing::NiceMock<test_mocks::MockBatteryAdc> battery_adc_{};
    ::testing::StrictMock<test_mocks::MockPumpActuator> pump_{};
    ::testing::StrictMock<test_mocks::MockPowerControl> power_{};

    rtos::Mutex settings_mutex_{};
    rtos::Mutex telemetry_mutex_{};
    domain::SettingsStore settings_{flash_, settings_mutex_};
    domain::TelemetryStore telemetry_{telemetry_mutex_};
    test_fakes::FakeClock clock_{1000u};
    domain::SensorService sensors_{nullptr, nullptr, soil_adc_, battery_adc_, settings_, telemetry_, clock_};
    domain::WateringController controller_{pump_, sensors_, settings_, power_, clock_};
};

TEST_F(WateringControllerTest, StopsAfterSingleAttemptWhenTargetMoistureReached) {
    // Raw 1400 -> 100% moisture (>= kTargetMoisturePct = 90%)
    ON_CALL(soil_adc_, readRawFiltered()).WillByDefault(Return(1400u));

    domain::WateringPhase phase_at_start = domain::WateringPhase::Idle;
    {
        InSequence seq;
        EXPECT_CALL(pump_, softStart()).WillOnce(Invoke([&]() {
            phase_at_start = controller_.phase();
        }));
        EXPECT_CALL(pump_, stop());
        EXPECT_CALL(power_, rtcCounter()).WillOnce(Return(8888u));
        EXPECT_CALL(flash_, save(_)).WillOnce(Return(true));
    }

    controller_.runProcedure();

    EXPECT_EQ(phase_at_start, domain::WateringPhase::Pumping);
    EXPECT_EQ(controller_.phase(), domain::WateringPhase::Idle);
    EXPECT_EQ(settings_.get().last_watering_rtc, 8888u);
    // 3s pump + >10s soak stabilization (all simulated in <1 ms via FakeClock!)
    EXPECT_GE(clock_.totalDelayMs(), 13000u);
}

TEST_F(WateringControllerTest, RunsExactlyMaxAttemptsWhenSoilStaysDry) {
    // Raw 4065 -> 0% moisture (< 90% on every attempt)
    ON_CALL(soil_adc_, readRawFiltered()).WillByDefault(Return(4065u));

    EXPECT_CALL(pump_, softStart()).Times(domain::WateringController::kMaxAttempts);
    EXPECT_CALL(pump_, stop()).Times(domain::WateringController::kMaxAttempts);
    EXPECT_CALL(power_, rtcCounter()).WillOnce(Return(9999u));

    domain::ports::PersistedRecord saved{};
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));

    controller_.runProcedure();

    EXPECT_EQ(controller_.phase(), domain::WateringPhase::Idle);
    EXPECT_EQ(saved.last_watering_rtc, 9999u);
}

} // namespace
