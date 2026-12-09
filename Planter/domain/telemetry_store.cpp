/**
 * @file telemetry_store.cpp
 * @brief Implementation of @ref domain::TelemetryStore.
 */

#include "telemetry_store.hpp"

namespace domain {

TelemetryStore::TelemetryStore(rtos::Mutex& mutex) : mutex_(mutex) {}

void TelemetryStore::updateAir(int32_t temp_c_x100, uint8_t air_hum_pct) {
    rtos::LockGuard lock(mutex_);
    data_.temp_c_x100 = temp_c_x100;
    data_.air_hum_pct = air_hum_pct;
}

void TelemetryStore::updateLight(uint32_t lux) {
    rtos::LockGuard lock(mutex_);
    data_.light_lux = lux;
}

void TelemetryStore::updateSoil(uint16_t raw, uint8_t moisture_pct) {
    rtos::LockGuard lock(mutex_);
    data_.soil_raw = raw;
    data_.soil_hum_pct = moisture_pct;
}

void TelemetryStore::updateBattery(uint16_t centi_v, uint8_t pct) {
    rtos::LockGuard lock(mutex_);
    data_.battery_centi_v = centi_v;
    data_.battery_pct = pct;
}

TelemetrySnapshot TelemetryStore::snapshot() const {
    rtos::LockGuard lock(mutex_);
    return data_;
}

} // namespace domain
