/**
 * @file sensor_service.hpp
 * @brief Orchestrates non-blocking readings from air, light, soil, and battery sensors.
 */

#ifndef PLANTER_DOMAIN_SENSOR_SERVICE_HPP_
#define PLANTER_DOMAIN_SENSOR_SERVICE_HPP_

#include <cstdint>
#include "air_sensor.h"
#include "battery_adc.hpp"
#include "light_sensor.h"
#include "settings.hpp"
#include "soil_adc.hpp"
#include "telemetry_store.hpp"

namespace domain {

/**
 * @brief Reads environmental sensors via Virtual APIs and publishes results to @ref TelemetryStore.
 */
class SensorService {
public:
    SensorService(struct air_sensor* air,
                  struct light_sensor* light,
                  bsp::SoilAdc& soil_adc,
                  bsp::BatteryAdc& battery_adc,
                  const SettingsStore& settings,
                  TelemetryStore& telemetry);

    /** @brief Perform non-blocking air measurement (start + osDelay + read) and store result. */
    bool sampleAir();

    /** @brief Take 3 light samples, apply a 3-point median filter, and store result. */
    bool sampleLightMedian();

    /** @brief Read filtered soil ADC, convert using calibration, store and return moisture %. */
    uint8_t sampleSoil();

    /** @brief Read raw soil ADC without updating telemetry (used during calibration). */
    uint16_t readSoilRaw();

    /** @brief Measure battery voltage and SoC %, store and return percentage. */
    uint8_t sampleBattery();

private:
    static uint32_t median3(uint32_t a, uint32_t b, uint32_t c);

    struct air_sensor* air_;
    struct light_sensor* light_;
    bsp::SoilAdc& soil_adc_;
    bsp::BatteryAdc& battery_adc_;
    const SettingsStore& settings_;
    TelemetryStore& telemetry_;
};

} // namespace domain

#endif /* PLANTER_DOMAIN_SENSOR_SERVICE_HPP_ */
