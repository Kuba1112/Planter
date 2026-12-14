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

TEST_F(Tsl25911Test, SaturationDoesNotReturnZeroAndLowGainMeasuresFullSunlight) {
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);

    // Saturated at GAIN_MEDIUM (ch0 = ch1 = 37888): must report saturated=true and high lux (NOT 0!)
    i2c_.enqueueReadResponse(buildTslChannels(37888u, 37888u));
    struct tsl25911_data out{};
    ASSERT_EQ(tsl25911_proxy_read_data(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_TRUE(out.saturated);
    EXPECT_GT(out.lux, 5000u);

    // Switch to GAIN_LOW (1x): can measure >20,000 lux (Succulent profile) without saturation!
    ASSERT_EQ(tsl25911_proxy_set_gain(&proxy_, TSL25911_GAIN_LOW), DRIVER_STATUS_OK);
    EXPECT_EQ(proxy_.config.gain, TSL25911_GAIN_LOW);

    // GAIN_LOW (1x), 100 ms: cpl_x1000 = 100*1000/408 = 245
    // ch0 = 8000, ch1 = 1500 -> lux1 = (8000000 - 2460000)/245 = 22612 lux
    i2c_.enqueueReadResponse(buildTslChannels(8000u, 1500u));
    ASSERT_EQ(tsl25911_proxy_read_data(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_FALSE(out.saturated);
    EXPECT_GT(out.lux, 20000u);

    // Saturation even at GAIN_LOW reports 88,000 lux fallback (never 0!)
    i2c_.enqueueReadResponse(buildTslChannels(37888u, 37888u));
    ASSERT_EQ(tsl25911_proxy_read_data(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_TRUE(out.saturated);
    EXPECT_EQ(out.lux, static_cast<uint32_t>(TSL25911_SATURATED_LUX_FALLBACK));
}

TEST_F(Tsl25911Test, AdapterAgcStepsDownOnSaturationAndStepsUpInDarkness) {
    i2c_.enqueueReadResponse({0x50u});
    ASSERT_EQ(tsl25911_proxy_configure(&proxy_, i2c_.handle(), &cfg_), DRIVER_STATUS_OK);
    ASSERT_EQ(proxy_.config.gain, TSL25911_GAIN_MEDIUM);

    struct tsl25911_adapter adapter{};
    ASSERT_EQ(tsl25911_adapter_init(&adapter, &proxy_), DRIVER_STATUS_OK);
    struct light_sensor* iface = tsl25911_adapter_as_light_sensor(&adapter);

    // 1. Saturated reading at MEDIUM -> AGC steps gain down to LOW
    i2c_.enqueueReadResponse(buildTslChannels(37000u, 37000u));
    struct light_sensor_data data{};
    ASSERT_EQ(light_sensor_read(iface, &data), DRIVER_STATUS_OK);
    EXPECT_GT(data.lux, 0u);
    EXPECT_EQ(proxy_.config.gain, TSL25911_GAIN_LOW);

    // 2. Low-light reading (ch0 = 20) at LOW -> AGC steps gain back up to MEDIUM
    i2c_.enqueueReadResponse(buildTslChannels(20u, 2u));
    ASSERT_EQ(light_sensor_read(iface, &data), DRIVER_STATUS_OK);
    EXPECT_EQ(proxy_.config.gain, TSL25911_GAIN_MEDIUM);

    // 3. Another dim reading (ch0 = 15) at MEDIUM -> AGC steps gain up to HIGH
    i2c_.enqueueReadResponse(buildTslChannels(15u, 1u));
    ASSERT_EQ(light_sensor_read(iface, &data), DRIVER_STATUS_OK);
    EXPECT_EQ(proxy_.config.gain, TSL25911_GAIN_HIGH);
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
