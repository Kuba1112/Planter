#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>

#include "fakes/fff_hal.hpp"
#include "fakes/rtos_host_inspect.hpp"
#include "flash_storage.hpp"

namespace {

alignas(8) std::array<uint8_t, 1024u> g_fake_flash_page{};

HAL_StatusTypeDef eraseRamPage(FLASH_EraseInitTypeDef* erase, uint32_t* page_error) {
    if ((erase == nullptr) || (erase->PageAddress != reinterpret_cast<uintptr_t>(g_fake_flash_page.data()))) {
        return HAL_ERROR;
    }
    g_fake_flash_page.fill(0xFFu);
    if (page_error != nullptr) {
        *page_error = 0xFFFFFFFFu;
    }
    return HAL_OK;
}

HAL_StatusTypeDef programRamPage(uint32_t type, uintptr_t address, uint64_t data) {
    const uintptr_t base = reinterpret_cast<uintptr_t>(g_fake_flash_page.data());
    if ((address < base) || (address >= base + g_fake_flash_page.size())) {
        return HAL_ERROR;
    }
    const size_t offset = static_cast<size_t>(address - base);
    if (type == FLASH_TYPEPROGRAM_HALFWORD) {
        const uint16_t v = static_cast<uint16_t>(data & 0xFFFFu);
        std::memcpy(&g_fake_flash_page[offset], &v, sizeof(v));
        return HAL_OK;
    }
    if (type == FLASH_TYPEPROGRAM_WORD) {
        const uint32_t v = static_cast<uint32_t>(data & 0xFFFFFFFFu);
        std::memcpy(&g_fake_flash_page[offset], &v, sizeof(v));
        return HAL_OK;
    }
    return HAL_ERROR;
}

class FlashStorageTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        rtos::host_stats::reset();
        g_fake_flash_page.fill(0xFFu);
        HAL_FLASHEx_Erase_fake.custom_fake = eraseRamPage;
        HAL_FLASH_Program_fake.custom_fake = programRamPage;
    }

    bsp::FlashStorage storage_{reinterpret_cast<uintptr_t>(g_fake_flash_page.data())};
};

TEST_F(FlashStorageTest, ErasedPageReturnsFalseOnLoadAndZeroBleEpoch) {
    bsp::PersistedRecord out{};
    EXPECT_FALSE(storage_.load(out));
    EXPECT_EQ(storage_.readBleEpoch(), 0u);
}

TEST_F(FlashStorageTest, SaveThenLoadRoundTripsAllFieldsAndLocksFlash) {
    bsp::PersistedRecord in{};
    in.calib_min = 1350u;
    in.calib_max = 3920u;
    in.watering_point = 35u;
    in.watering_time = 4u;
    in.plant_index = 2u;
    in.last_watering_rtc = 0x12345678u;
    in.ble_counter_epoch = 42000u;

    ASSERT_TRUE(storage_.save(in));
    EXPECT_EQ(rtos::host_stats::g_scheduler_locks, 1u);
    EXPECT_EQ(rtos::host_stats::g_critical_enters, 0u); // Must NOT disable IRQs during erase
    EXPECT_EQ(HAL_FLASH_Unlock_fake.call_count, 1u);
    EXPECT_EQ(HAL_FLASHEx_Erase_fake.call_count, 1u);
    EXPECT_EQ(HAL_FLASH_Program_fake.call_count, 7u);
    EXPECT_EQ(HAL_FLASH_Lock_fake.call_count, 1u);

    bsp::PersistedRecord out{};
    ASSERT_TRUE(storage_.load(out));
    EXPECT_EQ(out.calib_min, in.calib_min);
    EXPECT_EQ(out.calib_max, in.calib_max);
    EXPECT_EQ(out.watering_point, in.watering_point);
    EXPECT_EQ(out.watering_time, in.watering_time);
    EXPECT_EQ(out.plant_index, in.plant_index);
    EXPECT_EQ(out.last_watering_rtc, in.last_watering_rtc);
    EXPECT_EQ(out.ble_counter_epoch, in.ble_counter_epoch);
    EXPECT_EQ(storage_.readBleEpoch(), 42000u);
}

TEST_F(FlashStorageTest, EraseFailureStillLocksFlashAndReturnsFalse) {
    HAL_FLASHEx_Erase_fake.custom_fake = nullptr;
    HAL_FLASHEx_Erase_fake.return_val = HAL_ERROR;

    bsp::PersistedRecord in{};
    EXPECT_FALSE(storage_.save(in));
    EXPECT_EQ(HAL_FLASH_Program_fake.call_count, 0u);
    EXPECT_EQ(HAL_FLASH_Lock_fake.call_count, 1u);
}

} // namespace
