/**
 * @file settings.cpp
 * @brief Implementation of @ref domain::UserSettings and @ref domain::SettingsStore.
 */

#include "settings.hpp"
#include "plant_profile.hpp"

namespace domain {

uint8_t UserSettings::rawToMoisturePercent(uint16_t raw) const {
    uint16_t cmin = calib_min;
    uint16_t cmax = calib_max;
    if (cmax <= cmin) {
        cmin = kDefaultCalibMin;
        cmax = kDefaultCalibMax;
    }
    if (raw <= cmin) {
        return 100u;
    }
    if (raw >= cmax) {
        return 0u;
    }

    const uint32_t numerator = static_cast<uint32_t>(cmax - raw) * 100u;
    const uint32_t denominator = static_cast<uint32_t>(cmax - cmin);
    return static_cast<uint8_t>(numerator / denominator);
}

uint16_t UserSettings::wateringPointRaw() const {
    uint16_t cmin = calib_min;
    uint16_t cmax = calib_max;
    if (cmax <= cmin) {
        cmin = kDefaultCalibMin;
        cmax = kDefaultCalibMax;
    }
    const uint32_t range = static_cast<uint32_t>(cmax - cmin);
    return static_cast<uint16_t>(cmax - ((static_cast<uint32_t>(watering_point) * range) / 100u));
}

void UserSettings::sanitizeCalibration() {
    if (calib_max <= static_cast<uint16_t>(calib_min + 100u)) {
        if (calib_min > static_cast<uint16_t>(calib_max + 100u)) {
            const uint16_t tmp = calib_max;
            calib_max = calib_min;
            calib_min = tmp;
        } else {
            calib_min = kDefaultCalibMin;
            calib_max = kDefaultCalibMax;
        }
    }
    if (plant_index >= kNumPlantProfiles) {
        plant_index = 0u;
    }
    if (watering_point > kMaxWateringPoint) {
        watering_point = kMaxWateringPoint;
    }
    if (watering_time_s < kMinWateringTimeS) {
        watering_time_s = kDefaultWateringTimeS;
    } else if (watering_time_s > kMaxWateringTimeS) {
        watering_time_s = kMaxWateringTimeS;
    }
}

SettingsStore::SettingsStore(const ports::IFlashStorage& flash, rtos::Mutex& mutex)
    : flash_(flash), mutex_(mutex) {}

void SettingsStore::load(uint32_t current_rtc) {
    rtos::LockGuard lock(mutex_);
    ports::PersistedRecord rec{};
    if (flash_.load(rec)) {
        settings_.calib_min = rec.calib_min;
        settings_.calib_max = rec.calib_max;
        settings_.watering_point = rec.watering_point;
        settings_.watering_time_s = (rec.watering_time > 0u) ? rec.watering_time : UserSettings::kDefaultWateringTimeS;
        settings_.plant_index = (rec.plant_index < kNumPlantProfiles) ? rec.plant_index : 0u;
        settings_.last_watering_rtc =
            ((rec.last_watering_rtc == 0xFFFFFFFFu) || (rec.last_watering_rtc == 0u))
                ? current_rtc
                : rec.last_watering_rtc;
        ble_epoch_ = rec.ble_counter_epoch;
        settings_.sanitizeCalibration();
    } else {
        settings_ = UserSettings{};
        settings_.last_watering_rtc = current_rtc;
        ble_epoch_ = 0u;
    }
}

UserSettings SettingsStore::get() const {
    rtos::LockGuard lock(mutex_);
    return settings_;
}

bool SettingsStore::persistLocked() const {
    ports::PersistedRecord rec{};
    rec.calib_min = settings_.calib_min;
    rec.calib_max = settings_.calib_max;
    rec.watering_point = settings_.watering_point;
    rec.watering_time = settings_.watering_time_s;
    rec.plant_index = settings_.plant_index;
    rec.last_watering_rtc = settings_.last_watering_rtc;
    rec.ble_counter_epoch = ble_epoch_;
    return flash_.save(rec);
}

bool SettingsStore::updateAndSave(const UserSettings& next) {
    rtos::LockGuard lock(mutex_);
    settings_ = next;
    settings_.sanitizeCalibration();
    return persistLocked();
}

bool SettingsStore::updateLastWatering(uint32_t rtc_now) {
    rtos::LockGuard lock(mutex_);
    settings_.last_watering_rtc = rtc_now;
    return persistLocked();
}

bool SettingsStore::updateBleEpoch(uint32_t epoch) {
    rtos::LockGuard lock(mutex_);
    ble_epoch_ = epoch;
    return persistLocked();
}

uint32_t SettingsStore::bleEpoch() const {
    rtos::LockGuard lock(mutex_);
    return ble_epoch_;
}

} // namespace domain
