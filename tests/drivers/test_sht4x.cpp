#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "fakes/fff_i2c_bus.hpp"
#include "sht4x_adapter.h"
#include "sht4x_proxy.h"

namespace {

uint8_t sensirionCrc8(uint8_t msb, uint8_t lsb) {
    const uint8_t data[2] = {msb, lsb};
    uint8_t crc = 0xFFu;
    for (uint8_t b : data) {
        crc ^= b;
        for (int bit = 0; bit < 8; ++bit) {
            crc = ((crc & 0x80u) != 0u) ? static_cast<uint8_t>((crc << 1u) ^ 0x31u)
                                        : static_cast<uint8_t>(crc << 1u);
        }
    }
    return crc;
}

std::vector<uint8_t> buildSht4xFrame(uint16_t t_ticks, uint16_t rh_ticks) {
    const uint8_t t_msb = static_cast<uint8_t>(t_ticks >> 8u);
    const uint8_t t_lsb = static_cast<uint8_t>(t_ticks & 0xFFu);
    const uint8_t rh_msb = static_cast<uint8_t>(rh_ticks >> 8u);
    const uint8_t rh_lsb = static_cast<uint8_t>(rh_ticks & 0xFFu);
    return {t_msb, t_lsb, sensirionCrc8(t_msb, t_lsb),
            rh_msb, rh_lsb, sensirionCrc8(rh_msb, rh_lsb)};
}

class Sht4xTest : public ::testing::Test {
protected:
    void SetUp() override {
        i2c_.reset();
        ASSERT_EQ(sht4x_proxy_init(&proxy_), DRIVER_STATUS_OK);
    }

    test_fakes::FffI2cBus i2c_{};
    struct sht4x_proxy proxy_{};
};

TEST_F(Sht4xTest, OperationsFailBeforeConfigure) {
    struct sht4x_data data{};
    uint32_t wait_ms = 0u;

    EXPECT_EQ(sht4x_proxy_start_measurement(&proxy_), DRIVER_STATUS_ESTATE);
    EXPECT_EQ(sht4x_proxy_read_measurement(&proxy_, &data), DRIVER_STATUS_ESTATE);
    EXPECT_EQ(sht4x_proxy_get_conversion_time_ms(&proxy_, &wait_ms), DRIVER_STATUS_ESTATE);
}

TEST_F(Sht4xTest, RejectsInvalidArguments) {
    EXPECT_EQ(sht4x_proxy_init(nullptr), DRIVER_STATUS_EINVAL);
    EXPECT_EQ(sht4x_proxy_configure(nullptr, i2c_.handle(), SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_EINVAL);
    EXPECT_EQ(sht4x_proxy_configure(&proxy_, nullptr, SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_EINVAL);
    EXPECT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), 0x07u, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_EINVAL);
    EXPECT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), 0x78u, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_EINVAL);
}

TEST_F(Sht4xTest, ConfigureSendsSoftResetAndPropagatesBusFailure) {
    i2c_.enqueueWriteStatus(DRIVER_STATUS_EIO);
    EXPECT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_EIO);
    EXPECT_FALSE(proxy_.is_initialized);

    ASSERT_EQ(i2c_.writes().size(), 1u);
    EXPECT_EQ(i2c_.writes()[0].dev_addr, SHT4X_DEFAULT_I2C_ADDR);
    ASSERT_EQ(i2c_.writes()[0].data.size(), 1u);
    EXPECT_EQ(i2c_.writes()[0].data[0], 0x94u); // Soft reset command
}

TEST_F(Sht4xTest, PrecisionCommandsAndConversionTimes) {
    struct Case {
        enum sht4x_precision prec;
        uint8_t cmd;
        uint32_t wait_ms;
    };
    const Case cases[] = {
        {SHT4X_PRECISION_HIGH, 0xFDu, 10u},
        {SHT4X_PRECISION_MEDIUM, 0xF6u, 5u},
        {SHT4X_PRECISION_LOW, 0xE0u, 2u},
    };

    for (const auto& c : cases) {
        i2c_.reset();
        ASSERT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), SHT4X_DEFAULT_I2C_ADDR, c.prec),
                  DRIVER_STATUS_OK);
        uint32_t wait_ms = 0u;
        ASSERT_EQ(sht4x_proxy_get_conversion_time_ms(&proxy_, &wait_ms), DRIVER_STATUS_OK);
        EXPECT_EQ(wait_ms, c.wait_ms);

        ASSERT_EQ(sht4x_proxy_start_measurement(&proxy_), DRIVER_STATUS_OK);
        ASSERT_EQ(i2c_.writes().size(), 2u); // soft reset + measure
        EXPECT_EQ(i2c_.writes()[1].data, std::vector<uint8_t>{c.cmd});
    }
}

TEST_F(Sht4xTest, ReadsValidPositiveAndNegativeTemperatureAndClampsHumidity) {
    ASSERT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_OK);

    // Mid-scale: T = -45 + 175 * (32768 / 65535) ≈ 42.50 C (4250), RH = -6 + 125 * 0.5 ≈ 56%
    i2c_.enqueueReadResponse(buildSht4xFrame(32768u, 32768u));
    struct sht4x_data out{};
    ASSERT_EQ(sht4x_proxy_read_measurement(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_NEAR(out.temp_c_x100, 4250, 2);
    EXPECT_EQ(out.humidity_pct, 56u);

    // Minimum ticks: T = -45.00 C (-4500), RH raw = -6 -> clamped to 0%
    i2c_.enqueueReadResponse(buildSht4xFrame(0u, 0u));
    ASSERT_EQ(sht4x_proxy_read_measurement(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_EQ(out.temp_c_x100, -4500);
    EXPECT_EQ(out.humidity_pct, 0u);

    // Maximum ticks: T = +130.00 C (13000), RH raw = 119 -> clamped to 100%
    i2c_.enqueueReadResponse(buildSht4xFrame(65535u, 65535u));
    ASSERT_EQ(sht4x_proxy_read_measurement(&proxy_, &out), DRIVER_STATUS_OK);
    EXPECT_EQ(out.temp_c_x100, 13000);
    EXPECT_EQ(out.humidity_pct, 100u);
}

TEST_F(Sht4xTest, DetectsCorruptedCrcOnTemperatureOrHumidity) {
    ASSERT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_OK);

    auto bad_temp_crc = buildSht4xFrame(25000u, 30000u);
    bad_temp_crc[2] ^= 0x01u;
    i2c_.enqueueReadResponse(bad_temp_crc);

    struct sht4x_data out{};
    EXPECT_EQ(sht4x_proxy_read_measurement(&proxy_, &out), DRIVER_STATUS_ECRC);

    auto bad_rh_crc = buildSht4xFrame(25000u, 30000u);
    bad_rh_crc[5] ^= 0x80u;
    i2c_.enqueueReadResponse(bad_rh_crc);
    EXPECT_EQ(sht4x_proxy_read_measurement(&proxy_, &out), DRIVER_STATUS_ECRC);
}

TEST_F(Sht4xTest, AdapterExposesAirSensorVirtualApi) {
    ASSERT_EQ(sht4x_proxy_configure(&proxy_, i2c_.handle(), SHT4X_DEFAULT_I2C_ADDR, SHT4X_PRECISION_HIGH),
              DRIVER_STATUS_OK);

    struct sht4x_adapter adapter{};
    ASSERT_EQ(sht4x_adapter_init(&adapter, &proxy_), DRIVER_STATUS_OK);
    struct air_sensor* iface = sht4x_adapter_as_air_sensor(&adapter);
    ASSERT_NE(iface, nullptr);

    uint32_t wait_ms = 0u;
    ASSERT_EQ(air_sensor_start(iface, &wait_ms), DRIVER_STATUS_OK);
    EXPECT_EQ(wait_ms, 10u);

    // 25.00 C -> (2500 + 4500) * 65535 / 17500 = 26214
    // 50% RH  -> (50 + 6) * 65535 / 125 = 29360
    i2c_.enqueueReadResponse(buildSht4xFrame(26214u, 29360u));
    struct air_sensor_data air_data{};
    ASSERT_EQ(air_sensor_read(iface, &air_data), DRIVER_STATUS_OK);
    EXPECT_NEAR(air_data.temperature_c_x100, 2500, 2);
    EXPECT_EQ(air_data.humidity_pct, 50u);
}

} // namespace
