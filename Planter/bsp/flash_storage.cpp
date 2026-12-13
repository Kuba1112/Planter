/**
 * @file flash_storage.cpp
 * @brief Implementation of @ref bsp::FlashStorage.
 */

#include "flash_storage.hpp"
#include "main.h"
#include "mutex.hpp"

namespace bsp {

namespace {
constexpr std::uintptr_t kOffCalibMin    = 0x00u;
constexpr std::uintptr_t kOffCalibMax    = 0x02u;
constexpr std::uintptr_t kOffWaterPoint  = 0x04u;
constexpr std::uintptr_t kOffWaterTime   = 0x06u;
constexpr std::uintptr_t kOffPlantIdx    = 0x08u;
constexpr std::uintptr_t kOffLastWater   = 0x0Cu; /* 4-byte aligned */
constexpr std::uintptr_t kOffBleCounter  = 0x10u; /* 4-byte aligned */

inline uint16_t readHalfWord(std::uintptr_t addr) {
    return *reinterpret_cast<volatile const uint16_t*>(addr);
}

inline uint32_t readWord(std::uintptr_t addr) {
    return *reinterpret_cast<volatile const uint32_t*>(addr);
}
} // namespace

bool FlashStorage::load(PersistedRecord& out) const {
    const uint16_t calib_min = readHalfWord(page_addr_ + kOffCalibMin);
    const uint16_t calib_max = readHalfWord(page_addr_ + kOffCalibMax);

    if ((calib_min == 0xFFFFu) && (calib_max == 0xFFFFu)) {
        return false;
    }

    out.calib_min = calib_min;
    out.calib_max = calib_max;
    out.watering_point = static_cast<uint8_t>(readHalfWord(page_addr_ + kOffWaterPoint));
    out.watering_time = static_cast<uint8_t>(readHalfWord(page_addr_ + kOffWaterTime));
    out.plant_index = static_cast<uint8_t>(readHalfWord(page_addr_ + kOffPlantIdx));
    out.last_watering_rtc = readWord(page_addr_ + kOffLastWater);
    const uint32_t epoch = readWord(page_addr_ + kOffBleCounter);
    out.ble_counter_epoch = (epoch == 0xFFFFFFFFu) ? 0u : epoch;
    return true;
}

uint32_t FlashStorage::readBleEpoch() const {
    const uint32_t epoch = readWord(page_addr_ + kOffBleCounter);
    return (epoch == 0xFFFFFFFFu) ? 0u : epoch;
}

bool FlashStorage::save(const PersistedRecord& rec) const {
    /* Suspend RTOS task switching without disabling IRQs so HAL_GetTick() timeouts stay active. */
    rtos::SchedulerLock lock;

    if (HAL_FLASH_Unlock() != HAL_OK) {
        return false;
    }

    FLASH_EraseInitTypeDef erase{};
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = page_addr_;
    erase.NbPages = 1u;

    uint32_t page_error = 0u;
    bool ok = (HAL_FLASHEx_Erase(&erase, &page_error) == HAL_OK);

    if (ok) {
        ok = (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, page_addr_ + kOffCalibMin, rec.calib_min) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, page_addr_ + kOffCalibMax, rec.calib_max) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, page_addr_ + kOffWaterPoint, rec.watering_point) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, page_addr_ + kOffWaterTime, rec.watering_time) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, page_addr_ + kOffPlantIdx, rec.plant_index) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, page_addr_ + kOffLastWater, rec.last_watering_rtc) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, page_addr_ + kOffBleCounter, rec.ble_counter_epoch) == HAL_OK);
    }

    (void)HAL_FLASH_Lock();
    return ok;
}

} // namespace bsp
