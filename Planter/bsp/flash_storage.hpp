/**
 * @file flash_storage.hpp
 * @brief Power-fail safe 2-page A/B append-only NVM journal with CRC-32 and wear leveling.
 *
 * Uses STM32F103 pages 62 & 63 (0x0800F800..0x0800FFFF, reserved in STM32F103C8TX_FLASH.ld).
 * Each slot is 32 bytes (32 slots/page -> 64x erase reduction over single-page overwrite).
 */

#ifndef PLANTER_BSP_FLASH_STORAGE_HPP_
#define PLANTER_BSP_FLASH_STORAGE_HPP_

#include <cstddef>
#include <cstdint>
#include "ports/i_flash_storage.hpp"

namespace bsp {

using PersistedRecord = domain::ports::PersistedRecord;

/**
 * @brief Reads and appends CRC-32 protected @ref PersistedRecord entries across two 1 KB Flash pages.
 */
class FlashStorage final : public domain::ports::IFlashStorage {
public:
    static constexpr std::uintptr_t kDefaultPageA = 0x0800F800u;
    static constexpr std::uintptr_t kDefaultPageB = 0x0800FC00u;
    static constexpr size_t kPageSize             = 1024u;
    static constexpr size_t kSlotSize             = 32u;
    static constexpr size_t kSlotsPerPage         = kPageSize / kSlotSize;

    explicit FlashStorage(std::uintptr_t page_a_addr = kDefaultPageA,
                          std::uintptr_t page_b_addr = kDefaultPageB)
        : page_addr_{page_a_addr, page_b_addr} {}

    /**
     * @brief Scan both NVM pages and load the newest record with valid magic, version, and CRC-32.
     * @param out Receives loaded values if a valid slot exists.
     * @return true if a valid record was found, false if NVM is empty or corrupted.
     */
    bool load(PersistedRecord& out) const override;

    /**
     * @brief Append @p rec to the active page (or rotate to the standby page when full).
     * @param rec Record to persist.
     * @return true on verified write, false on Flash unlock/erase/program failure.
     */
    bool save(const PersistedRecord& rec) const override;

    /**
     * @brief Read only the 32-bit BLE counter epoch from the newest valid record (0 if none).
     */
    uint32_t readBleEpoch() const override;

private:
    std::uintptr_t page_addr_[2];
};

} // namespace bsp

#endif /* PLANTER_BSP_FLASH_STORAGE_HPP_ */
