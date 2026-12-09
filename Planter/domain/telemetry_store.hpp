/**
 * @file telemetry_store.hpp
 * @brief Thread-safe snapshot container for latest sensor readings.
 */

#ifndef PLANTER_DOMAIN_TELEMETRY_STORE_HPP_
#define PLANTER_DOMAIN_TELEMETRY_STORE_HPP_

#include <cstdint>
#include "mutex.hpp"

namespace domain {

/** @brief Atomic snapshot of the latest environmental and system readings. */
struct TelemetrySnapshot {
    int32_t temp_c_x100{0};
    uint8_t air_hum_pct{0u};
    uint8_t soil_hum_pct{0u};
    uint16_t soil_raw{0u};
    uint32_t light_lux{0u};
    uint16_t battery_centi_v{0u};
    uint8_t battery_pct{0u};
};

/**
 * @brief Mutex-protected store allowing safe publication and reading of @ref TelemetrySnapshot.
 */
class TelemetryStore {
public:
    explicit TelemetryStore(rtos::Mutex& mutex);

    /** @brief Update ambient air temperature and humidity. */
    void updateAir(int32_t temp_c_x100, uint8_t air_hum_pct);

    /** @brief Update ambient light illuminance in lux. */
    void updateLight(uint32_t lux);

    /** @brief Update soil moisture raw ADC value and percentage. */
    void updateSoil(uint16_t raw, uint8_t moisture_pct);

    /** @brief Update battery voltage (0.01 V) and SoC percentage. */
    void updateBattery(uint16_t centi_v, uint8_t pct);

    /** @return Consistent copy of all latest telemetry fields. */
    TelemetrySnapshot snapshot() const;

private:
    rtos::Mutex& mutex_;
    TelemetrySnapshot data_{};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_TELEMETRY_STORE_HPP_ */
