/**
 * @file flash_storage.hpp
 * @brief Persistent settings and BLE counter epoch storage in STM32F103 internal Flash.
 */

#ifndef PLANTER_BSP_FLASH_STORAGE_HPP_
#define PLANTER_BSP_FLASH_STORAGE_HPP_

#include <cstdint>
#include "ports/i_flash_storage.hpp"

namespace bsp {

/**
 * @brief Persisted record layout stored in the last 1 KB Flash page (0x0800FC00).
 */
using PersistedRecord = domain::ports::PersistedRecord;

/**
 * @brief Reads and writes @ref PersistedRecord to STM32F103 internal Flash.
 */
class FlashStorage final : public domain::ports::IFlashStorage {
public:
    static constexpr std::uintptr_t kDefaultPageAddr = 0x0800FC00u;

    explicit FlashStorage(std::uintptr_t page_addr = kDefaultPageAddr)
        : page_addr_(page_addr) {}

    /**
     * @brief Load persisted record from Flash.
     * @param out Receives loaded values if Flash is initialized.
     * @return true if valid data was present, false if Flash page is erased (0xFFFF).
     */
    bool load(PersistedRecord& out) const override;

    /**
     * @brief Erase the storage page and program @p rec inside an IRQ critical section.
     * @param rec Record to persist.
     * @return true on success, false on erase/program failure.
     */
    bool save(const PersistedRecord& rec) const override;

    /**
     * @brief Read only the 32-bit BLE counter epoch from Flash (returns 0 if erased).
     */
    uint32_t readBleEpoch() const override;

private:
    std::uintptr_t page_addr_;
};

} // namespace bsp

#endif /* PLANTER_BSP_FLASH_STORAGE_HPP_ */
