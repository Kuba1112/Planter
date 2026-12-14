/**
 * @file stm32_i2c_bus.hpp
 * @brief STM32 HAL implementation of the @ref i2c_bus Virtual API with RAII mutex protection.
 */

#ifndef PLANTER_BSP_STM32_I2C_BUS_HPP_
#define PLANTER_BSP_STM32_I2C_BUS_HPP_

#include <cstddef>
#include <cstdint>
#include "i2c_bus.h"
#include "main.h"
#include "mutex.hpp"

namespace bsp {

/**
 * @brief Concrete STM32 I2C bus adapter implementing the C Virtual API @ref i2c_bus.
 */
class Stm32I2cBus {
public:
    /**
     * @brief Construct an I2C bus wrapper bound to a HAL handle and RTOS mutex.
     * @param hi2c       STM32 HAL I2C handle.
     * @param mutex      Mutex protecting concurrent bus transactions.
     * @param timeout_ms HAL I2C transaction timeout in milliseconds.
     */
    Stm32I2cBus(I2C_HandleTypeDef* hi2c, rtos::Mutex& mutex, uint32_t timeout_ms = 100u);

    Stm32I2cBus(const Stm32I2cBus&) = delete;
    Stm32I2cBus& operator=(const Stm32I2cBus&) = delete;

    /** @return Pointer to the C Virtual API @ref i2c_bus interface. */
    struct i2c_bus* asI2cBus() { return &node_.base; }

    /** @return Total number of I2C bus recovery sequences triggered since boot. */
    uint32_t recoveryCount() const { return recovery_count_; }

    /** @return Total number of unrecovered I2C transaction failures since boot. */
    uint32_t errorCount() const { return error_count_; }

private:
    struct Node {
        struct i2c_bus base;
        Stm32I2cBus* owner;
    };

    void recoverBus();

    static Stm32I2cBus* fromIface(struct i2c_bus* iface);
    static driver_status_t writeCb(struct i2c_bus* iface, uint8_t dev_addr, const uint8_t* data, size_t len);
    static driver_status_t readCb(struct i2c_bus* iface, uint8_t dev_addr, uint8_t* data, size_t len);
    static driver_status_t memWriteCb(struct i2c_bus* iface, uint8_t dev_addr, uint8_t reg_addr, const uint8_t* data, size_t len);
    static driver_status_t memReadCb(struct i2c_bus* iface, uint8_t dev_addr, uint8_t reg_addr, uint8_t* data, size_t len);

    static const struct i2c_bus_ops kOps;

    Node node_;
    I2C_HandleTypeDef* hi2c_;
    rtos::Mutex& mutex_;
    uint32_t timeout_ms_;
    uint32_t recovery_count_{0u};
    uint32_t error_count_{0u};
};

} // namespace bsp

#endif /* PLANTER_BSP_STM32_I2C_BUS_HPP_ */
