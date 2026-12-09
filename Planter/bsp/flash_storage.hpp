/**
 * @file flash_storage.hpp
 * @brief Persistent settings and BLE counter epoch storage in STM32F103 internal Flash.
 */

#ifndef PLANTER_BSP_FLASH_STORAGE_HPP_
#define PLANTER_BSP_FLASH_STORAGE_HPP_

#include <cstdint>

namespace bsp {

/**
 * @brief Persisted record layout stored in the last 1 KB Flash page (0x0800FC00).
 */
struct PersistedRecord {
    uint16_t calib_min;
    uint16_t calib_max;
    uint8_t watering_point;
    uint8_t watering_time;
    uint8_t plant_index;
    uint32_t last_watering_rtc;
    uint32_t ble_counter_epoch;
};

/**
 * @brief Reads and writes @ref PersistedRecord to STM32F103 internal Flash.
 */
class FlashStorage {
public:
    /**
     * @brief Load persisted record from Flash.
     * @param out Receives loaded values if Flash is initialized.
     * @return true if valid data was present, false if Flash page is erased (0xFFFF).
     */
    bool load(PersistedRecord& out) const;

    /**
     * @brief Erase the storage page and program @p rec inside an IRQ critical section.
     * @param rec Record to persist.
     * @return true on success, false on erase/program failure.
     */
    bool save(const PersistedRecord& rec) const;

    /**
     * @brief Read only the 32-bit BLE counter epoch from Flash (returns 0 if erased).
     */
    uint32_t readBleEpoch() const;
};

} // namespace bsp

#endif /* PLANTER_BSP_FLASH_STORAGE_HPP_ */
