#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>

#include "fakes/fff_hal.hpp"
#include "fakes/rtos_host_inspect.hpp"
#include "flash_storage.hpp"

namespace {

alignas(8) std::array<uint8_t, bsp::FlashStorage::kPageSize> g_fake_page_a{};
alignas(8) std::array<uint8_t, bsp::FlashStorage::kPageSize> g_fake_page_b{};

uint8_t* mapAddress(uintptr_t addr, size_t len) {
    const uintptr_t base_a = reinterpret_cast<uintptr_t>(g_fake_page_a.data());
    const uintptr_t base_b = reinterpret_cast<uintptr_t>(g_fake_page_b.data());
    if ((addr >= base_a) && ((addr + len) <= (base_a + g_fake_page_a.size()))) {
        return &g_fake_page_a[static_cast<size_t>(addr - base_a)];
    }
    if ((addr >= base_b) && ((addr + len) <= (base_b + g_fake_page_b.size()))) {
        return &g_fake_page_b[static_cast<size_t>(addr - base_b)];
    }
    return nullptr;
}

HAL_StatusTypeDef eraseRamPage(FLASH_EraseInitTypeDef* erase, uint32_t* page_error) {
    if (erase == nullptr) {
        return HAL_ERROR;
    }
    if (erase->PageAddress == reinterpret_cast<uintptr_t>(g_fake_page_a.data())) {
        g_fake_page_a.fill(0xFFu);
    } else if (erase->PageAddress == reinterpret_cast<uintptr_t>(g_fake_page_b.data())) {
        g_fake_page_b.fill(0xFFu);
    } else {
        return HAL_ERROR;
    }
    if (page_error != nullptr) {
        *page_error = 0xFFFFFFFFu;
    }
    return HAL_OK;
}

HAL_StatusTypeDef programRamPage(uint32_t type, uintptr_t address, uint64_t data) {
    if (type == FLASH_TYPEPROGRAM_WORD) {
        uint8_t* dst = mapAddress(address, sizeof(uint32_t));
        if (dst == nullptr) {
            return HAL_ERROR;
        }
        const uint32_t v = static_cast<uint32_t>(data & 0xFFFFFFFFu);
        std::memcpy(dst, &v, sizeof(v));
        return HAL_OK;
    }
    return HAL_ERROR;
}

class FlashStorageTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        rtos::host_stats::reset();
        g_fake_page_a.fill(0xFFu);
        g_fake_page_b.fill(0xFFu);
        HAL_FLASHEx_Erase_fake.custom_fake = eraseRamPage;
        HAL_FLASH_Program_fake.custom_fake = programRamPage;
    }

    bsp::FlashStorage storage_{
        reinterpret_cast<uintptr_t>(g_fake_page_a.data()),
        reinterpret_cast<uintptr_t>(g_fake_page_b.data())
    };
};

TEST_F(FlashStorageTest, ErasedPagesReturnFalseOnLoadAndZeroBleEpoch) {
    bsp::PersistedRecord out{};
    EXPECT_FALSE(storage_.load(out));
    EXPECT_EQ(storage_.readBleEpoch(), 0u);
}

TEST_F(FlashStorageTest, AppendsThirtyTwoRecordsWithZeroErasesAndSchedulerLock) {
    for (uint32_t i = 0u; i < bsp::FlashStorage::kSlotsPerPage; ++i) {
        bsp::PersistedRecord in{};
        in.calib_min = static_cast<uint16_t>(1200u + i);
        in.calib_max = 3900u;
        in.watering_point = 35u;
        in.watering_time = 4u;
        in.plant_index = 2u;
        in.last_watering_rtc = 1000u + i;
        in.ble_counter_epoch = 5000u + i * 1000u;

        ASSERT_TRUE(storage_.save(in));
    }

    // 32 appends on Page A -> 0 Flash page erases!
    EXPECT_EQ(HAL_FLASHEx_Erase_fake.call_count, 0u);
    EXPECT_EQ(rtos::host_stats::g_scheduler_locks, bsp::FlashStorage::kSlotsPerPage);
    EXPECT_EQ(rtos::host_stats::g_critical_enters, 0u);

    bsp::PersistedRecord out{};
    ASSERT_TRUE(storage_.load(out));
    EXPECT_EQ(out.calib_min, 1231u);
    EXPECT_EQ(out.last_watering_rtc, 1031u);
    EXPECT_EQ(out.ble_counter_epoch, 36000u);
    EXPECT_EQ(storage_.readBleEpoch(), 36000u);
}

TEST_F(FlashStorageTest, RotatesToStandbyPageOnThirtyThirdWriteAndErasesOldPage) {
    bsp::PersistedRecord rec{};
    rec.calib_min = 1400u;
    rec.calib_max = 4000u;
    rec.watering_point = 30u;
    rec.watering_time = 3u;
    rec.plant_index = 1u;

    for (uint32_t i = 0u; i < bsp::FlashStorage::kSlotsPerPage; ++i) {
        rec.ble_counter_epoch = (i + 1u) * 1000u;
        ASSERT_TRUE(storage_.save(rec));
    }
    ASSERT_EQ(HAL_FLASHEx_Erase_fake.call_count, 0u);

    // 33rd write triggers A -> B rotation: erases B, writes slot 0 on B, then erases A
    rec.ble_counter_epoch = 99000u;
    ASSERT_TRUE(storage_.save(rec));
    EXPECT_EQ(HAL_FLASHEx_Erase_fake.call_count, 2u);

    bsp::PersistedRecord out{};
    ASSERT_TRUE(storage_.load(out));
    EXPECT_EQ(out.ble_counter_epoch, 99000u);

    // Page A is completely erased again; next append goes to slot 1 of Page B with 0 erases
    EXPECT_EQ(g_fake_page_a[0], 0xFFu);
    rec.ble_counter_epoch = 100000u;
    ASSERT_TRUE(storage_.save(rec));
    EXPECT_EQ(HAL_FLASHEx_Erase_fake.call_count, 2u);
    EXPECT_EQ(storage_.readBleEpoch(), 100000u);
}

TEST_F(FlashStorageTest, PowerFailCorruptedLatestSlotFallsBackToPreviousValidRecord) {
    bsp::PersistedRecord rec1{1300u, 3800u, 25u, 3u, 0u, 1111u, 10000u};
    bsp::PersistedRecord rec2{1400u, 3900u, 35u, 5u, 1u, 2222u, 20000u};
    ASSERT_TRUE(storage_.save(rec1));
    ASSERT_TRUE(storage_.save(rec2));

    // Simulate power cut corrupting CRC of slot 1 (bytes 32..63)
    g_fake_page_a[bsp::FlashStorage::kSlotSize + bsp::FlashStorage::kSlotSize - 1u] ^= 0xFFu;

    // load() must automatically recover rec1 with intact CRC-32!
    bsp::PersistedRecord out{};
    ASSERT_TRUE(storage_.load(out));
    EXPECT_EQ(out.calib_min, 1300u);
    EXPECT_EQ(out.ble_counter_epoch, 10000u);

    // Next save must skip the corrupted slot 1 and append cleanly into erased slot 2
    bsp::PersistedRecord rec3{1500u, 4000u, 40u, 4u, 2u, 3333u, 30000u};
    ASSERT_TRUE(storage_.save(rec3));
    ASSERT_TRUE(storage_.load(out));
    EXPECT_EQ(out.calib_min, 1500u);
    EXPECT_EQ(out.ble_counter_epoch, 30000u);
}

TEST_F(FlashStorageTest, StandbyEraseFailurePreservesActivePageAndLocksFlash) {
    bsp::PersistedRecord rec{1400u, 4000u, 30u, 3u, 1u, 555u, 7000u};
    for (uint32_t i = 0u; i < bsp::FlashStorage::kSlotsPerPage; ++i) {
        ASSERT_TRUE(storage_.save(rec));
    }

    HAL_FLASHEx_Erase_fake.custom_fake = nullptr;
    HAL_FLASHEx_Erase_fake.return_val = HAL_ERROR;

    rec.ble_counter_epoch = 88000u;
    EXPECT_FALSE(storage_.save(rec));
    EXPECT_EQ(HAL_FLASH_Lock_fake.call_count, bsp::FlashStorage::kSlotsPerPage + 1u);

    // Previous data on Page A must still be 100% intact!
    EXPECT_EQ(storage_.readBleEpoch(), 7000u);
}

TEST_F(FlashStorageTest, BlocksFlashUnlockAndWriteWhenPvdBrownoutIsActive) {
    Safety_IsBrownoutActive_fake.return_val = 1u;

    domain::ports::PersistedRecord rec{};
    rec.ble_counter_epoch = 42000u;

    EXPECT_FALSE(storage_.save(rec));
    EXPECT_EQ(HAL_FLASH_Unlock_fake.call_count, 0u);
    EXPECT_EQ(HAL_FLASHEx_Erase_fake.call_count, 0u);
    EXPECT_EQ(HAL_FLASH_Program_fake.call_count, 0u);
}

} // namespace
