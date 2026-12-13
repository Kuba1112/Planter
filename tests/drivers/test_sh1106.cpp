#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "fakes/fff_i2c_bus.hpp"
#include "sh1106_adapter.h"
#include "sh1106_proxy.h"

namespace {

class Sh1106Test : public ::testing::Test {
protected:
    void SetUp() override {
        i2c_.reset();
        ASSERT_EQ(sh1106_proxy_init(&proxy_), DRIVER_STATUS_OK);
    }

    test_fakes::FffI2cBus i2c_{};
    struct sh1106_proxy proxy_{};
};

TEST_F(Sh1106Test, RejectsOperationsBeforeConfigureAndOutOfRangeCursor) {
    const uint8_t sample[4] = {1u, 2u, 3u, 4u};
    EXPECT_EQ(sh1106_proxy_set_cursor(&proxy_, 0u, 0u), DRIVER_STATUS_ESTATE);
    EXPECT_EQ(sh1106_proxy_write_data(&proxy_, sample, sizeof(sample)), DRIVER_STATUS_ESTATE);

    ASSERT_EQ(sh1106_proxy_configure(&proxy_, i2c_.handle(), SH1106_DEFAULT_I2C_ADDR),
              DRIVER_STATUS_OK);

    EXPECT_EQ(sh1106_proxy_set_cursor(&proxy_, SH1106_NUM_PAGES, 0u), DRIVER_STATUS_ERANGE);
    EXPECT_EQ(sh1106_proxy_set_cursor(&proxy_, 0u, SH1106_NUM_COLS), DRIVER_STATUS_ERANGE);
    EXPECT_EQ(sh1106_proxy_write_data(&proxy_, sample, 0u), DRIVER_STATUS_EINVAL);
    EXPECT_EQ(sh1106_proxy_write_data(&proxy_, sample, SH1106_NUM_COLS + 1u), DRIVER_STATUS_EINVAL);
}

TEST_F(Sh1106Test, ConfigureSendsInitSequenceAndClearsAllPages) {
    ASSERT_EQ(sh1106_proxy_configure(&proxy_, i2c_.handle(), SH1106_DEFAULT_I2C_ADDR),
              DRIVER_STATUS_OK);
    EXPECT_TRUE(proxy_.is_initialized);

    // First command is Display OFF (0xAE) on control byte 0x00
    ASSERT_FALSE(i2c_.writes().empty());
    EXPECT_EQ(i2c_.writes()[0].reg_addr, 0x00u);
    EXPECT_EQ(i2c_.writes()[0].data, std::vector<uint8_t>{0xAEu});

    // Count 132-byte zero page writes (control byte 0x40)
    size_t data_pages = 0u;
    for (const auto& w : i2c_.writes()) {
        if (w.reg_addr == 0x40u) {
            EXPECT_EQ(w.data.size(), static_cast<size_t>(SH1106_NUM_COLS));
            ++data_pages;
        }
    }
    EXPECT_EQ(data_pages, static_cast<size_t>(SH1106_NUM_PAGES));
}

TEST_F(Sh1106Test, SetCursorMarshalsPageAndColumnNibbles) {
    ASSERT_EQ(sh1106_proxy_configure(&proxy_, i2c_.handle(), SH1106_DEFAULT_I2C_ADDR),
              DRIVER_STATUS_OK);
    const size_t before = i2c_.writes().size();

    // page = 3 -> 0xB3, col = 0x25 (37) -> low 0x05, high 0x12
    ASSERT_EQ(sh1106_proxy_set_cursor(&proxy_, 3u, 0x25u), DRIVER_STATUS_OK);
    ASSERT_EQ(i2c_.writes().size(), before + 3u);
    EXPECT_EQ(i2c_.writes()[before + 0u].data, std::vector<uint8_t>{0xB3u});
    EXPECT_EQ(i2c_.writes()[before + 1u].data, std::vector<uint8_t>{0x05u});
    EXPECT_EQ(i2c_.writes()[before + 2u].data, std::vector<uint8_t>{0x12u});
}

TEST_F(Sh1106Test, AdapterRoutesSleepWakeupAndContrast) {
    ASSERT_EQ(sh1106_proxy_configure(&proxy_, i2c_.handle(), SH1106_DEFAULT_I2C_ADDR),
              DRIVER_STATUS_OK);

    struct sh1106_adapter adapter{};
    ASSERT_EQ(sh1106_adapter_init(&adapter, &proxy_), DRIVER_STATUS_OK);
    struct display* disp = sh1106_adapter_as_display(&adapter);
    ASSERT_NE(disp, nullptr);

    const size_t before = i2c_.writes().size();
    ASSERT_EQ(display_sleep(disp), DRIVER_STATUS_OK);
    ASSERT_EQ(display_wakeup(disp), DRIVER_STATUS_OK);
    ASSERT_EQ(display_set_contrast(disp, 0x7Fu), DRIVER_STATUS_OK);

    ASSERT_EQ(i2c_.writes().size(), before + 4u);
    EXPECT_EQ(i2c_.writes()[before + 0u].data, std::vector<uint8_t>{0xAEu});
    EXPECT_EQ(i2c_.writes()[before + 1u].data, std::vector<uint8_t>{0xAFu});
    EXPECT_EQ(i2c_.writes()[before + 2u].data, std::vector<uint8_t>{0x81u});
    EXPECT_EQ(i2c_.writes()[before + 3u].data, std::vector<uint8_t>{0x7Fu});
}

} // namespace
