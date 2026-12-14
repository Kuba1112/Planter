/**
 * @file flash_storage.cpp
 * @brief Implementation of 2-page A/B append-only @ref bsp::FlashStorage with CRC-32.
 */

#include "flash_storage.hpp"
#include <cstring>
#include "main.h"
#include "mutex.hpp"
#include "safety_failsafe.h"

namespace bsp {

namespace {

constexpr uint32_t kNvmMagic   = 0x504C4E56u; /* "PLNV" */
constexpr uint16_t kNvmVersion = 1u;
constexpr uint32_t kErasedWord = 0xFFFFFFFFu;

struct NvmSlot {
    uint32_t magic;
    uint16_t version;
    uint16_t reserved;
    uint32_t sequence;
    uint16_t calib_min;
    uint16_t calib_max;
    uint8_t  watering_point;
    uint8_t  watering_time;
    uint8_t  plant_index;
    uint8_t  pad;
    uint32_t last_watering_rtc;
    uint32_t ble_counter_epoch;
    uint32_t crc32; /* Must remain the final word (atomic commit marker). */
};

static_assert(sizeof(NvmSlot) == FlashStorage::kSlotSize, "NvmSlot must be exactly 32 bytes");
static_assert((sizeof(NvmSlot) % 4u) == 0u, "NvmSlot must be 4-byte aligned");

constexpr size_t kWordsPerSlot = sizeof(NvmSlot) / sizeof(uint32_t);

uint32_t computeCrc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = static_cast<uint32_t>(-(static_cast<int32_t>(crc & 1u)));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

uint32_t slotCrc(const NvmSlot& slot) {
    return computeCrc32(reinterpret_cast<const uint8_t*>(&slot), sizeof(NvmSlot) - sizeof(slot.crc32));
}

void readSlotRaw(std::uintptr_t addr, NvmSlot& out) {
    uint32_t words[kWordsPerSlot];
    const volatile uint32_t* src = reinterpret_cast<const volatile uint32_t*>(addr);
    for (size_t i = 0u; i < kWordsPerSlot; ++i) {
        words[i] = src[i];
    }
    std::memcpy(&out, words, sizeof(out));
}

bool isSlotErased(std::uintptr_t addr) {
    const volatile uint32_t* src = reinterpret_cast<const volatile uint32_t*>(addr);
    for (size_t i = 0u; i < kWordsPerSlot; ++i) {
        if (src[i] != kErasedWord) {
            return false;
        }
    }
    return true;
}

bool isSlotValid(const NvmSlot& slot) {
    return (slot.magic == kNvmMagic) &&
           (slot.version == kNvmVersion) &&
           (slot.sequence > 0u) &&
           (slot.crc32 == slotCrc(slot));
}

struct LatestMatch {
    bool found{false};
    uint8_t page_idx{0u};
    size_t slot_idx{0u};
    NvmSlot slot{};
};

LatestMatch findLatest(const std::uintptr_t pages[2]) {
    LatestMatch best{};
    for (uint8_t p = 0u; p < 2u; ++p) {
        for (size_t s = 0u; s < FlashStorage::kSlotsPerPage; ++s) {
            NvmSlot cand{};
            readSlotRaw(pages[p] + s * FlashStorage::kSlotSize, cand);
            if (isSlotValid(cand)) {
                if (!best.found || (cand.sequence > best.slot.sequence)) {
                    best.found = true;
                    best.page_idx = p;
                    best.slot_idx = s;
                    best.slot = cand;
                }
            }
        }
    }
    return best;
}

size_t findNextErasedSlot(std::uintptr_t page_addr) {
    /* Return the first slot index after the last non-erased slot so partially
     * written/corrupted slots from an interrupted write are skipped safely. */
    size_t next_free = 0u;
    for (size_t s = 0u; s < FlashStorage::kSlotsPerPage; ++s) {
        if (!isSlotErased(page_addr + s * FlashStorage::kSlotSize)) {
            next_free = s + 1u;
        }
    }
    return next_free;
}

bool erasePage(std::uintptr_t page_addr) {
    FLASH_EraseInitTypeDef erase{};
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = page_addr;
    erase.NbPages = 1u;
    uint32_t page_error = 0u;
    return HAL_FLASHEx_Erase(&erase, &page_error) == HAL_OK;
}

bool programAndVerifySlot(std::uintptr_t addr, const NvmSlot& slot) {
    uint32_t words[kWordsPerSlot];
    std::memcpy(words, &slot, sizeof(words));

    /* Program payload words first; commit CRC-32 (final word) last. */
    for (size_t i = 0u; i < kWordsPerSlot; ++i) {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i * sizeof(uint32_t), words[i]) != HAL_OK) {
            return false;
        }
    }

    NvmSlot readback{};
    readSlotRaw(addr, readback);
    return isSlotValid(readback) && (readback.sequence == slot.sequence);
}

NvmSlot buildSlot(const PersistedRecord& rec, uint32_t seq) {
    NvmSlot slot{};
    slot.magic = kNvmMagic;
    slot.version = kNvmVersion;
    slot.reserved = 0xFFFFu;
    slot.sequence = seq;
    slot.calib_min = rec.calib_min;
    slot.calib_max = rec.calib_max;
    slot.watering_point = rec.watering_point;
    slot.watering_time = rec.watering_time;
    slot.plant_index = rec.plant_index;
    slot.pad = 0xFFu;
    slot.last_watering_rtc = rec.last_watering_rtc;
    slot.ble_counter_epoch = rec.ble_counter_epoch;
    slot.crc32 = slotCrc(slot);
    return slot;
}

} // namespace

bool FlashStorage::load(PersistedRecord& out) const {
    const LatestMatch latest = findLatest(page_addr_);
    if (!latest.found) {
        return false;
    }

    out.calib_min = latest.slot.calib_min;
    out.calib_max = latest.slot.calib_max;
    out.watering_point = latest.slot.watering_point;
    out.watering_time = latest.slot.watering_time;
    out.plant_index = latest.slot.plant_index;
    out.last_watering_rtc = latest.slot.last_watering_rtc;
    out.ble_counter_epoch = latest.slot.ble_counter_epoch;
    return true;
}

uint32_t FlashStorage::readBleEpoch() const {
    const LatestMatch latest = findLatest(page_addr_);
    return latest.found ? latest.slot.ble_counter_epoch : 0u;
}

bool FlashStorage::save(const PersistedRecord& rec) const {
    /* Refuse to unlock or write Flash while STM32 PVD signals VDD brownout. */
    if (Safety_IsBrownoutActive() != 0u) {
        return false;
    }

    /* Suspend RTOS task switching without disabling IRQs so HAL_GetTick() timeouts stay active. */
    rtos::SchedulerLock lock;

    const LatestMatch latest = findLatest(page_addr_);
    const uint8_t active_page = latest.found ? latest.page_idx : 0u;
    const uint32_t next_seq = latest.found ? (latest.slot.sequence + 1u) : 1u;
    const NvmSlot next_slot = buildSlot(rec, next_seq);

    if (HAL_FLASH_Unlock() != HAL_OK) {
        return false;
    }

    bool ok = false;
    const size_t free_slot = findNextErasedSlot(page_addr_[active_page]);

    if (free_slot < kSlotsPerPage) {
        /* Fast append path: no Flash erase required! */
        ok = programAndVerifySlot(page_addr_[active_page] + free_slot * kSlotSize, next_slot);
    } else {
        /* Page full: power-fail safe A/B rotation.
         * 1) Erase standby page (active page remains intact).
         * 2) Program & verify new slot 0 on standby page.
         * 3) Only after commit succeeds, erase old active page. */
        const uint8_t standby_page = static_cast<uint8_t>(1u - active_page);
        if (erasePage(page_addr_[standby_page]) &&
            programAndVerifySlot(page_addr_[standby_page], next_slot)) {
            (void)erasePage(page_addr_[active_page]);
            ok = true;
        }
    }

    (void)HAL_FLASH_Lock();
    return ok;
}

} // namespace bsp
