#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <fff.h>

#include <deque>

#include "air_sensor.h"
#include "fakes/fake_clock.hpp"
#include "light_sensor.h"
#include "mocks/bsp_mocks.hpp"
#include "mutex.hpp"
#include "sensor_service.hpp"
#include "settings.hpp"
#include "telemetry_store.hpp"

namespace {

using ::testing::_;
using ::testing::Return;

// FFF fakes for the C Virtual APIs (air_sensor_ops / light_sensor_ops)
FAKE_VALUE_FUNC(driver_status_t, fake_air_start, struct air_sensor*, uint32_t*);
FAKE_VALUE_FUNC(driver_status_t, fake_air_read, struct air_sensor*, struct air_sensor_data*);
FAKE_VALUE_FUNC(driver_status_t, fake_light_start, struct light_sensor*, uint32_t*);
FAKE_VALUE_FUNC(driver_status_t, fake_light_read, struct light_sensor*, struct light_sensor_data*);

struct SensorFakeState {
    uint32_t air_wait_ms{10u};
    int32_t air_temp_x100{2250};
    uint8_t air_hum_pct{55u};
    driver_status_t air_read_status{DRIVER_STATUS_OK};

    uint32_t light_wait_ms{120u};
    std::deque<uint32_t> light_lux_queue{};
    std::deque<driver_status_t> light_read_statuses{};
};

SensorFakeState* g_state = nullptr;

driver_status_t airStartCustom(struct air_sensor*, uint32_t* out_wait_ms) {
    *out_wait_ms = g_state->air_wait_ms;
    return DRIVER_STATUS_OK;
}

driver_status_t airReadCustom(struct air_sensor*, struct air_sensor_data* out) {
    if (g_state->air_read_status != DRIVER_STATUS_OK) {
        return g_state->air_read_status;
    }
    out->temperature_c_x100 = g_state->air_temp_x100;
    out->humidity_pct = g_state->air_hum_pct;
    return DRIVER_STATUS_OK;
}

driver_status_t lightStartCustom(struct light_sensor*, uint32_t* out_wait_ms) {
    *out_wait_ms = g_state->light_wait_ms;
    return DRIVER_STATUS_OK;
}

driver_status_t lightReadCustom(struct light_sensor*, struct light_sensor_data* out) {
    driver_status_t st = DRIVER_STATUS_OK;
    if (!g_state->light_read_statuses.empty()) {
        st = g_state->light_read_statuses.front();
        g_state->light_read_statuses.pop_front();
    }
    if (st != DRIVER_STATUS_OK) {
        return st;
    }
    out->lux = g_state->light_lux_queue.empty() ? 0u : g_state->light_lux_queue.front();
    if (!g_state->light_lux_queue.empty()) {
        g_state->light_lux_queue.pop_front();
    }
    return DRIVER_STATUS_OK;
}

class SensorServiceTest : public ::testing::Test {
protected:
    void SetUp() override {
        RESET_FAKE(fake_air_start);
        RESET_FAKE(fake_air_read);
        RESET_FAKE(fake_light_start);
        RESET_FAKE(fake_light_read);
        FFF_RESET_HISTORY();

        state_ = SensorFakeState{};
        g_state = &state_;

        fake_air_start_fake.custom_fake = airStartCustom;
        fake_air_read_fake.custom_fake = airReadCustom;
        fake_light_start_fake.custom_fake = lightStartCustom;
        fake_light_read_fake.custom_fake = lightReadCustom;

        ASSERT_TRUE(settings_mutex_.init());
        ASSERT_TRUE(telemetry_mutex_.init());

        EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));
        settings_.load(0u);
    }

    static constexpr struct air_sensor_ops kAirOps = {fake_air_start, fake_air_read};
    static constexpr struct light_sensor_ops kLightOps = {fake_light_start, fake_light_read};

    struct air_sensor air_{&kAirOps};
    struct light_sensor light_{&kLightOps};
    SensorFakeState state_{};

    ::testing::NiceMock<test_mocks::MockFlashStorage> flash_{};
    ::testing::StrictMock<test_mocks::MockSoilAdc> soil_adc_{};
    ::testing::StrictMock<test_mocks::MockBatteryAdc> battery_adc_{};
    rtos::Mutex settings_mutex_{};
    rtos::Mutex telemetry_mutex_{};
    domain::SettingsStore settings_{flash_, settings_mutex_};
    domain::TelemetryStore telemetry_{telemetry_mutex_};
    test_fakes::FakeClock clock_{};
    domain::SensorService service_{&air_, &light_, soil_adc_, battery_adc_, settings_, telemetry_, clock_};
};

TEST_F(SensorServiceTest, SampleAirDelaysAndPublishesTelemetry) {
    state_.air_wait_ms = 10u;
    state_.air_temp_x100 = 2475;
    state_.air_hum_pct = 62u;

    ASSERT_TRUE(service_.sampleAir());
    EXPECT_EQ(clock_.totalDelayMs(), 10u);
    const domain::TelemetrySnapshot snap = telemetry_.snapshot();
    EXPECT_EQ(snap.temp_c_x100, 2475);
    EXPECT_EQ(snap.air_hum_pct, 62u);
}

TEST_F(SensorServiceTest, SampleAirErrorDoesNotOverwritePreviousTelemetry) {
    telemetry_.updateAir(2100, 50u);
    state_.air_read_status = DRIVER_STATUS_ECRC;

    EXPECT_FALSE(service_.sampleAir());
    const domain::TelemetrySnapshot snap = telemetry_.snapshot();
    EXPECT_EQ(snap.temp_c_x100, 2100);
    EXPECT_EQ(snap.air_hum_pct, 50u);
}

TEST_F(SensorServiceTest, SampleLightMedianRejectsSingleSpike) {
    // 3 readings with a huge glitch spike -> median must be 1250
    state_.light_lux_queue = {1200u, 99999u, 1250u};

    ASSERT_TRUE(service_.sampleLightMedian());
    EXPECT_EQ(fake_light_read_fake.call_count, 3u);
    EXPECT_EQ(clock_.totalDelayMs(), 360u);
    EXPECT_EQ(telemetry_.snapshot().light_lux, 1250u);
}

TEST_F(SensorServiceTest, SampleLightSinglePerformsOneMeasurementCycle) {
    state_.light_lux_queue = {2345u};

    ASSERT_TRUE(service_.sampleLightSingle());
    EXPECT_EQ(fake_light_read_fake.call_count, 1u);
    EXPECT_EQ(clock_.totalDelayMs(), 120u);
    EXPECT_EQ(telemetry_.snapshot().light_lux, 2345u);
}

TEST_F(SensorServiceTest, SampleLightMedianAbortsOnErrorWithoutOverwriting) {
    telemetry_.updateLight(500u);
    state_.light_lux_queue = {1000u};
    state_.light_read_statuses = {DRIVER_STATUS_OK, DRIVER_STATUS_EIO};

    EXPECT_FALSE(service_.sampleLightMedian());
    EXPECT_EQ(fake_light_read_fake.call_count, 2u);
    EXPECT_EQ(telemetry_.snapshot().light_lux, 500u);
}

TEST_F(SensorServiceTest, SampleSoilAndBatteryPublishTelemetry) {
    // Default calib: min=1400, max=4065 -> midpoint 2732 => ~50%
    EXPECT_CALL(soil_adc_, readRawFiltered()).WillOnce(Return(2732u));
    const uint8_t soil_pct = service_.sampleSoil();
    EXPECT_EQ(soil_pct, 50u);
    EXPECT_EQ(telemetry_.snapshot().soil_raw, 2732u);
    EXPECT_EQ(telemetry_.snapshot().soil_hum_pct, 50u);

    EXPECT_CALL(battery_adc_, readVoltageCentiV()).WillOnce(Return(390u));
    EXPECT_CALL(battery_adc_, voltageToPercent(390u)).WillOnce(Return(65u));
    const uint8_t batt_pct = service_.sampleBattery();
    EXPECT_EQ(batt_pct, 65u);
    EXPECT_EQ(telemetry_.snapshot().battery_centi_v, 390u);
    EXPECT_EQ(telemetry_.snapshot().battery_pct, 65u);
}

TEST_F(SensorServiceTest, ConsecutiveAirAndLightErrorsInvalidateTelemetryAndTriggerLazyReinit) {
    telemetry_.updateAir(2200, 55u);
    telemetry_.updateLight(800u);
    ASSERT_TRUE(telemetry_.snapshot().air_valid);
    ASSERT_TRUE(telemetry_.snapshot().light_valid);

    uint32_t air_reinit_calls = 0u;
    uint32_t light_reinit_calls = 0u;
    service_.setAirReinitCallback(
        [](void* ctx) -> bool {
            ++(*static_cast<uint32_t*>(ctx));
            return true;
        },
        &air_reinit_calls);
    service_.setLightReinitCallback(
        [](void* ctx) -> bool {
            ++(*static_cast<uint32_t*>(ctx));
            return true;
        },
        &light_reinit_calls);

    // First 2 failures keep validity intact and do not re-init yet
    state_.air_read_status = DRIVER_STATUS_EIO;
    EXPECT_FALSE(service_.sampleAir());
    EXPECT_FALSE(service_.sampleAir());
    EXPECT_TRUE(telemetry_.snapshot().air_valid);
    EXPECT_EQ(air_reinit_calls, 0u);

    // 3rd consecutive failure invalidates air telemetry and triggers lazy re-init
    EXPECT_FALSE(service_.sampleAir());
    EXPECT_FALSE(telemetry_.snapshot().air_valid);
    EXPECT_EQ(air_reinit_calls, 1u);

    // Same for light sensor
    state_.light_read_statuses = {DRIVER_STATUS_EIO, DRIVER_STATUS_EIO, DRIVER_STATUS_EIO};
    EXPECT_FALSE(service_.sampleLightMedian());
    EXPECT_FALSE(service_.sampleLightMedian());
    EXPECT_TRUE(telemetry_.snapshot().light_valid);
    EXPECT_EQ(light_reinit_calls, 0u);

    EXPECT_FALSE(service_.sampleLightMedian());
    EXPECT_FALSE(telemetry_.snapshot().light_valid);
    EXPECT_EQ(light_reinit_calls, 1u);
}

TEST_F(SensorServiceTest, BatteryEmaSuppressesJitterPreservesRawVoltageAndSnapsOnCharging) {
    // Realistic linear mapping around 3.70..3.80 V (20..45%)
    auto mockLut = [](uint16_t cv) -> uint8_t {
        if (cv <= 370u) { return 20u; }
        if (cv >= 418u) { return 100u; }
        return static_cast<uint8_t>(20u + ((cv - 370u) * 80u) / 48u);
    };
    EXPECT_CALL(battery_adc_, voltageToPercent(_)).WillRepeatedly(::testing::Invoke(mockLut));

    // 1. Initial sample initializes immediately to 375 cV -> 28%
    EXPECT_CALL(battery_adc_, readVoltageCentiV()).WillOnce(Return(375u));
    const uint8_t initial_pct = service_.sampleBattery();
    EXPECT_EQ(initial_pct, mockLut(375u));
    EXPECT_EQ(telemetry_.snapshot().battery_centi_v, 375u);

    // 2. Small +/-1 cV jitter stays filtered & inside +/-2% hysteresis -> zero UI flicker
    EXPECT_CALL(battery_adc_, readVoltageCentiV())
        .WillOnce(Return(376u))
        .WillOnce(Return(374u))
        .WillOnce(Return(376u));
    EXPECT_EQ(service_.sampleBattery(), initial_pct);
    EXPECT_EQ(service_.sampleBattery(), initial_pct);
    EXPECT_EQ(service_.sampleBattery(), initial_pct);
    EXPECT_EQ(telemetry_.snapshot().battery_centi_v, 376u);

    // 3. Sudden drop to 340 cV (<3.45 V) is IMMEDIATELY visible in raw battery_centi_v for pump lockout
    EXPECT_CALL(battery_adc_, readVoltageCentiV()).WillOnce(Return(340u));
    (void)service_.sampleBattery();
    EXPECT_EQ(telemetry_.snapshot().battery_centi_v, 340u);

    // 4. Sudden +150 mV USB-C charging jump (e.g. 412 cV) snaps EMA & reported SoC immediately
    EXPECT_CALL(battery_adc_, readVoltageCentiV()).WillOnce(Return(412u));
    const uint8_t charged_pct = service_.sampleBattery();
    EXPECT_EQ(charged_pct, mockLut(412u));
    EXPECT_EQ(telemetry_.snapshot().battery_centi_v, 412u);
}

} // namespace
