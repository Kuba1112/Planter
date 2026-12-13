/**
 * @file settings.hpp
 * @brief Persistent user settings, soil calibration math, and thread-safe SettingsStore.
 */

#ifndef PLANTER_DOMAIN_SETTINGS_HPP_
#define PLANTER_DOMAIN_SETTINGS_HPP_

#include <cstdint>
#include "mutex.hpp"
#include "ports/i_flash_storage.hpp"

namespace domain {

/** @brief User-configurable plant and calibration parameters. */
struct UserSettings {
    static constexpr uint16_t kDefaultCalibMin = 1400u;
    static constexpr uint16_t kDefaultCalibMax = 4065u;
    static constexpr uint8_t  kDefaultWateringPoint = 30u;
    static constexpr uint8_t  kMinWateringTimeS = 1u;
    static constexpr uint8_t  kDefaultWateringTimeS = 3u;
    static constexpr uint8_t  kMaxWateringTimeS = 10u;
    static constexpr uint8_t  kMaxWateringPoint = 50u;

    uint16_t calib_min{kDefaultCalibMin};
    uint16_t calib_max{kDefaultCalibMax};
    uint8_t watering_point{kDefaultWateringPoint};
    uint8_t watering_time_s{kDefaultWateringTimeS};
    uint8_t plant_index{0u};
    uint32_t last_watering_rtc{0u};

    /** @brief Convert raw 12-bit soil ADC reading to 0..100% moisture using calibration. */
    uint8_t rawToMoisturePercent(uint16_t raw) const;

    /** @brief Convert @c watering_point percentage to raw ADC threshold for HTR watchdog. */
    uint16_t wateringPointRaw() const;

    /** @brief Ensure calib_max > calib_min + 100 (swaps if inverted, falls back to defaults). */
    void sanitizeCalibration();
};

/**
 * @brief Thread-safe owner of @ref UserSettings and BLE counter epoch persisted in Flash.
 */
class SettingsStore {
public:
    SettingsStore(const ports::IFlashStorage& flash, rtos::Mutex& mutex);

    /** @brief Load settings from Flash (falling back to defaults + @p current_rtc if erased). */
    void load(uint32_t current_rtc);

    /** @brief Return a thread-safe copy of current settings. */
    UserSettings get() const;

    /** @brief Update settings in RAM and persist them to Flash. */
    bool updateAndSave(const UserSettings& next);

    /** @brief Update only the last watering RTC timestamp and persist to Flash. */
    bool updateLastWatering(uint32_t rtc_now);

    /** @brief Update the BLE counter epoch and persist the combined Flash record. */
    bool updateBleEpoch(uint32_t epoch);

    /** @return Current persisted BLE counter epoch. */
    uint32_t bleEpoch() const;

private:
    bool persistLocked() const;

    const ports::IFlashStorage& flash_;
    rtos::Mutex& mutex_;
    UserSettings settings_{};
    uint32_t ble_epoch_{0u};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_SETTINGS_HPP_ */
