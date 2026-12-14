/**
 * @file i_flash_storage.hpp
 * @brief Hardware-independent persistent storage port for domain settings and BLE epoch.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_FLASH_STORAGE_HPP_
#define PLANTER_DOMAIN_PORTS_I_FLASH_STORAGE_HPP_

#include <cstdint>

namespace domain::ports {

/** @brief Persisted settings and monotonic BLE epoch record layout. */
struct PersistedRecord {
    uint16_t calib_min{0u};
    uint16_t calib_max{0u};
    uint8_t watering_point{0u};
    uint8_t watering_time{0u};
    uint8_t plant_index{0u};
    uint32_t last_watering_rtc{0u};
    uint32_t ble_counter_epoch{0u};
};

/** @brief Abstract non-volatile storage interface. */
class IFlashStorage {
public:
protected:
    ~IFlashStorage() = default;

public:

    virtual bool load(PersistedRecord& out) const = 0;
    virtual bool save(const PersistedRecord& rec) const = 0;
    virtual uint32_t readBleEpoch() const = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_FLASH_STORAGE_HPP_ */
