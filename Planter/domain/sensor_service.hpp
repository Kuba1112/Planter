/**
 * @file sensor_service.hpp
 * @brief Orchestrates non-blocking readings from air, light, soil, and battery sensors.
 */

#ifndef PLANTER_DOMAIN_SENSOR_SERVICE_HPP_
#define PLANTER_DOMAIN_SENSOR_SERVICE_HPP_

#include <cstdint>
#include "air_sensor.h"
#include "light_sensor.h"
#include "ports/i_battery_adc.hpp"
#include "ports/i_soil_adc.hpp"
#include "ports/i_system_clock.hpp"
#include "settings.hpp"
#include "telemetry_store.hpp"

namespace domain {

/**
 * @brief Reads environmental sensors via Virtual APIs and publishes results to @ref TelemetryStore.
 */
class SensorService {
public:
    static constexpr uint8_t  kMaxConsecutiveErrors    = 3u;
    static constexpr uint16_t kBatteryChargeJumpCentiV = 15u; /* +150 mV -> USB-C charging snap */
    static constexpr uint8_t  kBatterySocHysteresisPct = 2u;  /* +/-2% UI/HA deadband */
    using ReinitFn = bool (*)(void*);

    SensorService(struct air_sensor* air,
                  struct light_sensor* light,
                  ports::ISoilAdc& soil_adc,
                  ports::IBatteryAdc& battery_adc,
                  const SettingsStore& settings,
                  TelemetryStore& telemetry,
                  ports::ISystemClock& clock);

    /** @brief Perform non-blocking air measurement (start + delay + read) and store result. */
    bool sampleAir();

    /** @brief Take 3 light samples, apply a 3-point median filter, and store result. */
    bool sampleLightMedian();

    /** @brief Take a single low-power light sample (120 ms vs 360 ms) and store result. */
    bool sampleLightSingle();

    /** @brief Read filtered soil ADC, convert using calibration, store and return moisture %. */
    uint8_t sampleSoil();

    /** @brief Read raw soil ADC without updating telemetry (used during calibration). */
    uint16_t readSoilRaw();

    /** @brief Measure battery voltage and SoC %, store and return percentage. */
    uint8_t sampleBattery();

    /** @brief Register optional lazy re-init callback invoked after consecutive air errors. */
    void setAirReinitCallback(ReinitFn fn, void* ctx);

    /** @brief Register optional lazy re-init callback invoked after consecutive light errors. */
    void setLightReinitCallback(ReinitFn fn, void* ctx);

private:
    static uint32_t median3(uint32_t a, uint32_t b, uint32_t c);
    void onAirError();
    void onLightError();

    struct air_sensor* air_;
    struct light_sensor* light_;
    ports::ISoilAdc& soil_adc_;
    ports::IBatteryAdc& battery_adc_;
    const SettingsStore& settings_;
    TelemetryStore& telemetry_;
    ports::ISystemClock& clock_;
    ReinitFn air_reinit_fn_{nullptr};
    void* air_reinit_ctx_{nullptr};
    ReinitFn light_reinit_fn_{nullptr};
    void* light_reinit_ctx_{nullptr};
    uint8_t air_err_streak_{0u};
    uint8_t light_err_streak_{0u};
    bool battery_ema_init_{false};
    uint16_t battery_ema_cv_{0u};
    uint8_t battery_reported_pct_{0u};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_SENSOR_SERVICE_HPP_ */
