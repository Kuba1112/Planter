#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "fakes/fff_i2c_bus.hpp"
#include "tsl25911_adapter.h"
#include "tsl25911_proxy.h"

namespace {

std::vector<uint8_t> buildTslChannels(uint16_t ch0, uint16_t ch1) {
    return {
        static_cast<uint8_t>(ch0 & 0xFFu),
        static_cast<uint8_t>((ch0 >> 8u) & 0xFFu),
        static_cast<uint8_t>(ch1 & 0xFFu),
        static_cast<uint8_t>((ch1 >> 8u) & 0xFFu),
    };
}

class Tsl25911Test : public ::testing::Test {
protected:
    void SetUp() override {
        i2c_.reset();
        ASSERT_EQ(tsl25911_proxy_init(&proxy_), DRIVER_STATUS_OK);
        cfg_.i2c_address = TSL25911_DEFAULT_I2C_ADDR;
        cfg_.gain = TSL25911_GAIN_MEDIUM;
        cfg_.integration_time = TSL25911_INT_100MS;
    }

    test_fakes::FffI2cBus i2c_{};
    struct tsl25911_proxy proxy_{};
    struct tsl25911_config cfg_{};
};

TEST_F(Tsl25911Test, ConfigureVerifiesDeviceIdAndWritesControlRegister) {
    // Wrong device ID -> DRIVER_STATUS_EID
    i2c_.enqueueReadResponse({0x99u});
    EXPECT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_EID);
    EXPECT_FALSE(proxy_.is_initialized);

    // Valid device ID (0x50) -> writes CONTROL register (MEDIUM=1<<4 | INT_100MS=0 = 0x10)
    i2c_.reset();
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);
    EXPECT_TRUE(proxy_.is_initialized);

    ASSERT_EQ(i2c_.memReadRegs().size(), 1u);
    EXPECT_EQ(i2c_.memReadRegs()[0], 0xB2u); // CMD_NORMAL (0xA0) | REG_ID (0x12)
    ASSERT_EQ(i2c_.writes().size(), 1u);
    EXPECT_TRUE(i2c_.writes()[0].has_reg);
    EXPECT_EQ(i2c_.writes()[0].reg_addr, 0xA1u); // CMD_NORMAL | REG_CONTROL
    EXPECT_EQ(i2c_.writes()[0].data, std::vector<uint8_t>{0x10u});
}

TEST_F(Tsl25911Test, ComputesLuxFromDualChannels) {
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);

    // GAIN_MEDIUM (25), INT_100MS (100): cpl_x1000 = 100 * 25 * 1000 / 408 = 6127
    // ch0 = 10000, ch1 = 2000:
    //   lux1 = (10000*1000 - 2000*1640) / 6127 = 6720000 / 6127 = 1096
    //   lux2 = (10000*590 - 2000*860) / 6127   = 4180000 / 6127 = 682
    i2c_.enqueueReadResponse(buildTslChannels(10000u, 2000u));
    struct tsl25911_data out{};
    ASSERT_EQ(tsl25911_proxy_read_data(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_EQ(out.ch0, 10000u);
    EXPECT_EQ(out.ch1, 2000u);
    EXPECT_EQ(out.lux, 1096u);
}

TEST_F(Tsl25911Test, HighInfraredRatioClampsNegativeLuxToZero) {
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);

    // NOTE: Documents current behavior under full-sun saturation (ch0 == ch1 == 37888):
    // without AGC/saturation handling, both lux formulas go negative and clamp to 0 lux.
    i2c_.enqueueReadResponse(buildTslChannels(37888u, 37888u));
    struct tsl25911_data out{};
    ASSERT_EQ(tsl25911_proxy_read_data(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_EQ(out.lux, 0u);
}

TEST_F(Tsl25911Test, AdapterEnablesReturnsWaitMarginAndDisablesAfterRead) {
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);

    struct tsl25911_adapter adapter{};
    ASSERT_EQ(tsl25911_adapter_init(&adapter, &proxy_), DRIVER_STATUS_OK);
    struct light_sensor* iface = tsl25911_adapter_as_light_sensor(&adapter);
    ASSERT_NE(iface, nullptr);

    uint32_t wait_ms = 0u;
    ASSERT_EQ(light_sensor_start(iface, &wait_ms), DRIVER_STATUS_OK);
    EXPECT_EQ(wait_ms, 120u); // 100 ms integration + 20 ms margin

    // Verify ENABLE = PON | AEN (0x03)
    ASSERT_GE(i2c_.writes().size(), 2u);
    EXPECT_EQ(i2c_.writes().back().reg_addr, 0xA0u);
    EXPECT_EQ(i2c_.writes().back().data, std::vector<uint8_t>{0x03u});

    // Read measurement and verify sensor is powered back down (ENABLE = 0x00)
    i2c_.enqueueReadResponse(buildTslChannels(5000u, 1000u));
    struct light_sensor_data data{};
    ASSERT_EQ(light_sensor_read(iface, &data), DRIVER_STATUS_OK);
    EXPECT_GT(data.lux, 0u);
    EXPECT_EQ(i2c_.writes().back().reg_addr, 0xA0u);
    EXPECT_EQ(i2c_.writes().back().data, std::vector<uint8_t>{0x00u});
}

TEST_F(Tsl25911Test, AdapterStillDisablesSensorWhenReadFails) {
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);

    struct tsl25911_adapter adapter{};
    ASSERT_EQ(tsl25911_adapter_init(&adapter, &proxy_), DRIVER_STATUS_OK);
    struct light_sensor* iface = tsl25911_adapter_as_light_sensor(&adapter);

    i2c_.enqueueReadResponse({}, DRIVER_STATUS_EIO);
    struct light_sensor_data data{};
    EXPECT_EQ(light_sensor_read(iface, &data), DRIVER_STATUS_EIO);

    // Must still attempt to turn sensor OFF to save battery
    EXPECT_EQ(i2c_.writes().back().reg_addr, 0xA0u);
    EXPECT_EQ(i2c_.writes().back().data, std::vector<uint8_t>{0x00u});
}

} // namespace
