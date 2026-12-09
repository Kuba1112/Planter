/**
 * @file flash_storage.cpp
 * @brief Implementation of @ref bsp::FlashStorage.
 */

#include "flash_storage.hpp"
#include "main.h"
#include "mutex.hpp"

namespace bsp {

namespace {
constexpr uint32_t kPageAddr        = 0x0800FC00u;
constexpr uint32_t kAddrCalibMin    = kPageAddr + 0x00u;
constexpr uint32_t kAddrCalibMax    = kPageAddr + 0x02u;
constexpr uint32_t kAddrWaterPoint  = kPageAddr + 0x04u;
constexpr uint32_t kAddrWaterTime   = kPageAddr + 0x06u;
constexpr uint32_t kAddrPlantIdx    = kPageAddr + 0x08u;
constexpr uint32_t kAddrLastWater   = kPageAddr + 0x0Cu; /* 4-byte aligned */
constexpr uint32_t kAddrBleCounter  = kPageAddr + 0x10u; /* 4-byte aligned */

inline uint16_t readHalfWord(uint32_t addr) {
    return *reinterpret_cast<volatile const uint16_t*>(addr);
}

inline uint32_t readWord(uint32_t addr) {
    return *reinterpret_cast<volatile const uint32_t*>(addr);
}
} // namespace

bool FlashStorage::load(PersistedRecord& out) const {
    const uint16_t calib_min = readHalfWord(kAddrCalibMin);
    const uint16_t calib_max = readHalfWord(kAddrCalibMax);

    if ((calib_min == 0xFFFFu) && (calib_max == 0xFFFFu)) {
        return false;
    }

    out.calib_min = calib_min;
    out.calib_max = calib_max;
    out.watering_point = static_cast<uint8_t>(readHalfWord(kAddrWaterPoint));
    out.watering_time = static_cast<uint8_t>(readHalfWord(kAddrWaterTime));
    out.plant_index = static_cast<uint8_t>(readHalfWord(kAddrPlantIdx));
    out.last_watering_rtc = readWord(kAddrLastWater);
    const uint32_t epoch = readWord(kAddrBleCounter);
    out.ble_counter_epoch = (epoch == 0xFFFFFFFFu) ? 0u : epoch;
    return true;
}

uint32_t FlashStorage::readBleEpoch() const {
    const uint32_t epoch = readWord(kAddrBleCounter);
    return (epoch == 0xFFFFFFFFu) ? 0u : epoch;
}

bool FlashStorage::save(const PersistedRecord& rec) const {
    rtos::CriticalSection cs;

    if (HAL_FLASH_Unlock() != HAL_OK) {
        return false;
    }

    FLASH_EraseInitTypeDef erase{};
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = kPageAddr;
    erase.NbPages = 1u;

    uint32_t page_error = 0u;
    bool ok = (HAL_FLASHEx_Erase(&erase, &page_error) == HAL_OK);

    if (ok) {
        ok = (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, kAddrCalibMin, rec.calib_min) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, kAddrCalibMax, rec.calib_max) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, kAddrWaterPoint, rec.watering_point) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, kAddrWaterTime, rec.watering_time) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, kAddrPlantIdx, rec.plant_index) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, kAddrLastWater, rec.last_watering_rtc) == HAL_OK) &&
             (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, kAddrBleCounter, rec.ble_counter_epoch) == HAL_OK);
    }

    (void)HAL_FLASH_Lock();
    return ok;
}

} // namespace bsp
