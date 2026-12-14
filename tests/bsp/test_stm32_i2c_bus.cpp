#include <gtest/gtest.h>

#include <cstdint>

#include "fakes/fff_hal.hpp"
#include "mutex.hpp"
#include "stm32_i2c_bus.hpp"

namespace {

class Stm32I2cBusTest : public ::testing::Test {
protected:
    void SetUp() override {
        test_fakes::resetHalFakes();
        ASSERT_TRUE(mutex_.init());
        hi2c_.Instance = &i2c_regs_;
    }

    I2C_TypeDef i2c_regs_{};
    I2C_HandleTypeDef hi2c_{};
    rtos::Mutex mutex_{};
};

TEST_F(Stm32I2cBusTest, ShiftsSevenBitAddressAndRoutesAllOperations) {
    bsp::Stm32I2cBus bus(&hi2c_, mutex_, 50u);
    struct i2c_bus* iface = bus.asI2cBus();

    uint8_t tx[2] = {0x12u, 0x34u};
    uint8_t rx[2] = {};

    ASSERT_EQ(i2c_bus_write(iface, 0x44u, tx, sizeof(tx)), DRIVER_STATUS_OK);
    EXPECT_EQ(HAL_I2C_Master_Transmit_fake.call_count, 1u);
    EXPECT_EQ(HAL_I2C_Master_Transmit_fake.arg1_val, static_cast<uint16_t>(0x44u << 1u));
    EXPECT_EQ(HAL_I2C_Master_Transmit_fake.arg3_val, 2u);
    EXPECT_EQ(HAL_I2C_Master_Transmit_fake.arg4_val, 50u);

    ASSERT_EQ(i2c_bus_read(iface, 0x44u, rx, sizeof(rx)), DRIVER_STATUS_OK);
    EXPECT_EQ(HAL_I2C_Master_Receive_fake.arg1_val, static_cast<uint16_t>(0x44u << 1u));

    ASSERT_EQ(i2c_bus_mem_write(iface, 0x3Cu, 0x40u, tx, sizeof(tx)), DRIVER_STATUS_OK);
    EXPECT_EQ(HAL_I2C_Mem_Write_fake.arg1_val, static_cast<uint16_t>(0x3Cu << 1u));
    EXPECT_EQ(HAL_I2C_Mem_Write_fake.arg2_val, 0x40u);

    ASSERT_EQ(i2c_bus_mem_read(iface, 0x29u, 0xB2u, rx, sizeof(rx)), DRIVER_STATUS_OK);
    EXPECT_EQ(HAL_I2C_Mem_Read_fake.arg1_val, static_cast<uint16_t>(0x29u << 1u));
    EXPECT_EQ(HAL_I2C_Mem_Read_fake.arg2_val, 0xB2u);
}

TEST_F(Stm32I2cBusTest, ValidatesArgumentsAndMapsHalFailureToEio) {
    bsp::Stm32I2cBus bus(&hi2c_, mutex_, 50u);
    struct i2c_bus* iface = bus.asI2cBus();
    uint8_t buf[1] = {0xAAu};

    EXPECT_EQ(i2c_bus_write(iface, 0x44u, nullptr, 1u), DRIVER_STATUS_EINVAL);
    EXPECT_EQ(i2c_bus_write(iface, 0x44u, buf, 0u), DRIVER_STATUS_EINVAL);

    HAL_I2C_Master_Transmit_fake.return_val = HAL_ERROR;
    EXPECT_EQ(i2c_bus_write(iface, 0x44u, buf, 1u), DRIVER_STATUS_EIO);
    EXPECT_EQ(HAL_I2C_Master_Transmit_fake.call_count, 2u); // initial attempt + 1 retry
    EXPECT_EQ(HAL_I2C_DeInit_fake.call_count, 1u);
    EXPECT_EQ(HAL_I2C_Init_fake.call_count, 1u);
    EXPECT_EQ(bus.recoveryCount(), 1u);
    EXPECT_EQ(bus.errorCount(), 1u);
}

TEST_F(Stm32I2cBusTest, RecoversStuckBusAndSucceedsOnRetry) {
    bsp::Stm32I2cBus bus(&hi2c_, mutex_, 50u);
    struct i2c_bus* iface = bus.asI2cBus();
    uint8_t buf[2] = {0xAAu, 0x55u};

    // First attempt returns HAL_BUSY, SDA held low for 3 SCL clocks then released, retry returns HAL_OK
    HAL_StatusTypeDef tx_seq[2] = {HAL_BUSY, HAL_OK};
    SET_RETURN_SEQ(HAL_I2C_Master_Transmit, tx_seq, 2);

    GPIO_PinState sda_seq[4] = {GPIO_PIN_RESET, GPIO_PIN_RESET, GPIO_PIN_RESET, GPIO_PIN_SET};
    SET_RETURN_SEQ(HAL_GPIO_ReadPin, sda_seq, 4);

    ASSERT_EQ(i2c_bus_write(iface, 0x44u, buf, sizeof(buf)), DRIVER_STATUS_OK);
    EXPECT_EQ(HAL_I2C_DeInit_fake.call_count, 1u);
    EXPECT_EQ(HAL_I2C_Init_fake.call_count, 1u);
    EXPECT_EQ(HAL_GPIO_ReadPin_fake.call_count, 4u);
    EXPECT_EQ(bus.recoveryCount(), 1u);
    EXPECT_EQ(bus.errorCount(), 0u);
}

} // namespace
