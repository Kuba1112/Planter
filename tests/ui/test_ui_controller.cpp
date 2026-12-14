#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "display_renderer.hpp"
#include "fakes/fake_clock.hpp"
#include "fakes/fff_display.hpp"
#include "mocks/bsp_mocks.hpp"
#include "mutex.hpp"
#include "plant_stats.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "telemetry_store.hpp"
#include "ui_controller.hpp"

namespace {

using ::testing::_;
using ::testing::DoAll;
using ::testing::InSequence;
using ::testing::Return;
using ::testing::SaveArg;
using domain::ports::ButtonId;

class UiControllerTest : public ::testing::Test {
protected:
    void SetUp() override {
        disp_.reset();
        ASSERT_TRUE(settings_mutex_.init());
        ASSERT_TRUE(telemetry_mutex_.init());
        ASSERT_TRUE(stats_mutex_.init());

        EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));
        settings_.load(1000u);
    }

    test_fakes::FffDisplay disp_{};
    ui::DisplayRenderer renderer_{disp_.handle()};

    ::testing::NiceMock<test_mocks::MockFlashStorage> flash_{};
    ::testing::NiceMock<test_mocks::MockSoilAdc> soil_adc_{};
    ::testing::NiceMock<test_mocks::MockBatteryAdc> battery_adc_{};
    ::testing::NiceMock<test_mocks::MockPowerControl> power_{};
    ::testing::NiceMock<test_mocks::MockButtons> buttons_{};

    rtos::Mutex settings_mutex_{};
    rtos::Mutex telemetry_mutex_{};
    rtos::Mutex stats_mutex_{};

    domain::SettingsStore settings_{flash_, settings_mutex_};
    domain::TelemetryStore telemetry_{telemetry_mutex_};
    domain::PlantStatsTracker stats_{stats_mutex_};
    test_fakes::FakeClock clock_{500u};
    domain::SensorService sensors_{nullptr, nullptr, soil_adc_, battery_adc_, settings_, telemetry_, clock_};
    ui::UiController ui_{renderer_, telemetry_, settings_, stats_, sensors_, soil_adc_, power_, buttons_, clock_};
};

TEST_F(UiControllerTest, DetailsScreenTimesOutAfterInactivityWindow) {
    ON_CALL(battery_adc_, readVoltageCentiV()).WillByDefault(Return(395u));
    ON_CALL(battery_adc_, voltageToPercent(395u)).WillByDefault(Return(72u));
    ON_CALL(power_, rtcCounter()).WillByDefault(Return(1000u + 7200u));
    ON_CALL(buttons_, consumeClick(_)).WillByDefault(Return(false));

    const bool timed_out = ui_.runDetailsScreen();
    EXPECT_TRUE(timed_out);
    EXPECT_GT(clock_.totalDelayMs(), ui::UiController::kInactivityTimeoutMs);
    EXPECT_FALSE(disp_.writes().empty());
}

TEST_F(UiControllerTest, DetailsScreenExitsImmediatelyOnButtonPress) {
    ON_CALL(battery_adc_, readVoltageCentiV()).WillByDefault(Return(410u));
    ON_CALL(battery_adc_, voltageToPercent(410u)).WillByDefault(Return(90u));
    ON_CALL(power_, rtcCounter()).WillByDefault(Return(1000u));

    EXPECT_CALL(buttons_, consumeClick(ButtonId::A)).WillOnce(Return(false));
    EXPECT_CALL(buttons_, consumeClick(ButtonId::B)).WillOnce(Return(true));

    const bool timed_out = ui_.runDetailsScreen();
    EXPECT_FALSE(timed_out);
    EXPECT_EQ(clock_.totalDelayMs(), 0u);
}

TEST_F(UiControllerTest, SettingsMenuEditsWateringPointAndSavesOnButtonCHold) {
    // Default watering_point = 30.
    // Sequence:
    //  iter 0: B pressed -> selected moves 0 -> 1 (watering_point)
    //  iter 1: C short click (hold 100ms) -> edit_mode = true
    //  iter 2: A pressed -> watering_point increments 30 -> 31
    //  iter 3: C long hold (1200ms) -> saves settings, updates watchdog HTR, exits cleanly
    EXPECT_CALL(power_, sensorsPowerDown());
    EXPECT_CALL(power_, sensorsPowerUp());

    EXPECT_CALL(buttons_, isPressed(ButtonId::A))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(true))
        .WillRepeatedly(Return(false));

    EXPECT_CALL(buttons_, isPressed(ButtonId::B))
        .WillOnce(Return(true))
        .WillRepeatedly(Return(false));

    EXPECT_CALL(buttons_, isPressed(ButtonId::C))
        .WillOnce(Return(false))
        .WillOnce(Return(true))
        .WillOnce(Return(false))
        .WillOnce(Return(true));

    EXPECT_CALL(buttons_, measureHoldMs(ButtonId::C, 2000u))
        .WillOnce(Return(100u))
        .WillOnce(Return(1200u));

    EXPECT_CALL(buttons_, waitRelease(ButtonId::C, _)).Times(1);

    domain::ports::PersistedRecord saved{};
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));
    EXPECT_CALL(soil_adc_, setWatchdogThreshold(_)).Times(1);

    const bool timed_out = ui_.runSettingsMenu();
    EXPECT_FALSE(timed_out);
    EXPECT_EQ(saved.watering_point, 31u);
}

TEST_F(UiControllerTest, CalibrationFlowDisablesAndRestoresWatchdogAndPersistsNewBounds) {
    // Enter Settings (selected=0=calib):
    //  iter 0: C short click -> edit_mode = true
    //  iter 1: A pressed -> calib_trigger = true -> askCalibration -> A confirms -> runCalibration
    //    DRY step: soil raw = 3800, C confirms
    //    WET step: soil raw = 1200, C confirms
    //  iter 2: C long hold -> saves calibrated values and exits
    EXPECT_CALL(power_, sensorsPowerDown());
    EXPECT_CALL(power_, sensorsPowerUp());

    EXPECT_CALL(buttons_, isPressed(ButtonId::A))
        .WillOnce(Return(false))
        .WillOnce(Return(true))
        .WillRepeatedly(Return(false));
    EXPECT_CALL(buttons_, isPressed(ButtonId::B)).WillRepeatedly(Return(false));
    EXPECT_CALL(buttons_, isPressed(ButtonId::C))
        .WillOnce(Return(true))
        .WillOnce(Return(false))
        .WillOnce(Return(true));

    EXPECT_CALL(buttons_, measureHoldMs(ButtonId::C, 2000u))
        .WillOnce(Return(100u))
        .WillOnce(Return(1200u));
    EXPECT_CALL(buttons_, waitRelease(ButtonId::C, _)).Times(1);

    // askCalibration confirms with A; DRY and WET steps each confirm with C
    EXPECT_CALL(buttons_, consumeClick(ButtonId::A)).WillOnce(Return(true));
    EXPECT_CALL(buttons_, consumeClick(ButtonId::C))
        .WillOnce(Return(true))
        .WillOnce(Return(true));

    EXPECT_CALL(soil_adc_, watchdogThreshold()).WillOnce(Return(3200u));
    EXPECT_CALL(soil_adc_, readRawFiltered())
        .WillOnce(Return(3800u))
        .WillOnce(Return(1200u));

    {
        InSequence seq;
        EXPECT_CALL(soil_adc_, setWatchdogThreshold(4095u)); // disabled during calibration
        EXPECT_CALL(soil_adc_, setWatchdogThreshold(3200u)); // restored right after calibration
        EXPECT_CALL(soil_adc_, setWatchdogThreshold(_));     // updated on persistSettings
    }

    domain::ports::PersistedRecord saved{};
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));

    const bool timed_out = ui_.runSettingsMenu();
    EXPECT_FALSE(timed_out);
    EXPECT_EQ(saved.calib_min, 1200u);
    EXPECT_EQ(saved.calib_max, 3800u);
}

TEST_F(UiControllerTest, RenderWateringFaultFlushesLowBatteryAndOtherAlerts) {
    renderer_.flush();
    disp_.clearCapturedWrites();

    ui_.renderWateringFault(domain::WateringFault::LowBattery);
    EXPECT_FALSE(disp_.writes().empty());

    disp_.clearCapturedWrites();
    ui_.renderWateringFault(domain::WateringFault::DryRunNoWater);
    EXPECT_FALSE(disp_.writes().empty());

    disp_.clearCapturedWrites();
    ui_.renderWateringFault(domain::WateringFault::SensorOutOfRange);
    EXPECT_FALSE(disp_.writes().empty());
}

TEST_F(UiControllerTest, DetailsScreenOpensDiagnosticsOnButtonCAndExitsOnButtonPress) {
    ON_CALL(battery_adc_, readVoltageCentiV()).WillByDefault(Return(400u));
    ON_CALL(battery_adc_, voltageToPercent(400u)).WillByDefault(Return(80u));
    ON_CALL(power_, rtcCounter()).WillByDefault(Return(1000u));

    bool provider_called = false;
    auto provider = [](void* ctx) -> ui::DiagnosticsInfo {
        *static_cast<bool*>(ctx) = true;
        ui::DiagnosticsInfo info{};
        info.fw_version = "v1.0.0-abc1234";
        info.last_reset = "IWDG";
        info.reset_count = 4u;
        info.last_fault_pc = 0x08001234u;
        info.i2c_recoveries = 1u;
        info.i2c_errors = 2u;
        return info;
    };
    ui_.setDiagnosticsProvider(provider, &provider_called);

    /* First iteration on Details: A=false, B=false, C=true -> enters Diagnostics.
       First iteration on Diagnostics: A=true -> exits cleanly. */
    EXPECT_CALL(buttons_, consumeClick(ButtonId::A))
        .WillOnce(Return(false))
        .WillOnce(Return(true));
    EXPECT_CALL(buttons_, consumeClick(ButtonId::B))
        .WillOnce(Return(false));
    EXPECT_CALL(buttons_, consumeClick(ButtonId::C))
        .WillOnce(Return(true));

    const bool timed_out = ui_.runDetailsScreen();
    EXPECT_FALSE(timed_out);
    EXPECT_TRUE(provider_called);
    EXPECT_FALSE(disp_.writes().empty());
}

TEST_F(UiControllerTest, RefreshHomeSkipsRedundantFlushWhenTelemetryUnchanged) {
    telemetry_.updateAir(2350, 55u);
    telemetry_.updateSoil(2500u, 50u);
    telemetry_.updateBattery(390u, 65u);

    ui_.showHome();
    ASSERT_FALSE(disp_.writes().empty());

    // Calling refreshHome() with identical state must not issue any I2C display writes
    disp_.clearCapturedWrites();
    ui_.refreshHome();
    EXPECT_TRUE(disp_.writes().empty());

    // Changing any displayed value invalidates cache and flushes again
    telemetry_.updateAir(2400, 55u);
    ui_.refreshHome();
    EXPECT_FALSE(disp_.writes().empty());
}

} // namespace
