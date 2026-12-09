/**
 * @file stm32_i2c_bus.cpp
 * @brief Implementation of @ref bsp::Stm32I2cBus.
 */

#include "stm32_i2c_bus.hpp"

namespace bsp {

const struct i2c_bus_ops Stm32I2cBus::kOps = {
    .write = &Stm32I2cBus::writeCb,
    .read = &Stm32I2cBus::readCb,
    .mem_write = &Stm32I2cBus::memWriteCb,
    .mem_read = &Stm32I2cBus::memReadCb
};

Stm32I2cBus::Stm32I2cBus(I2C_HandleTypeDef* hi2c, rtos::Mutex& mutex, uint32_t timeout_ms)
    : node_{{&kOps}, this},
      hi2c_(hi2c),
      mutex_(mutex),
      timeout_ms_(timeout_ms) {}

Stm32I2cBus* Stm32I2cBus::fromIface(struct i2c_bus* iface) {
    if (iface == nullptr) {
        return nullptr;
    }
    Node* node = container_of(iface, Node, base);
    return node->owner;
}

driver_status_t Stm32I2cBus::writeCb(struct i2c_bus* iface,
                                     uint8_t dev_addr,
                                     const uint8_t* data,
                                     size_t len) {
    Stm32I2cBus* self = fromIface(iface);
    if ((self == nullptr) || (self->hi2c_ == nullptr) || (data == nullptr) || (len == 0u) || (len > 0xFFFFu)) {
        return DRIVER_STATUS_EINVAL;
    }

    rtos::LockGuard lock(self->mutex_);
    if (!lock.isLocked()) {
        return DRIVER_STATUS_EBUSY;
    }

    const HAL_StatusTypeDef rc = HAL_I2C_Master_Transmit(
        self->hi2c_,
        static_cast<uint16_t>(dev_addr << 1u),
        const_cast<uint8_t*>(data),
        static_cast<uint16_t>(len),
        self->timeout_ms_);
    return (rc == HAL_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

driver_status_t Stm32I2cBus::readCb(struct i2c_bus* iface,
                                    uint8_t dev_addr,
                                    uint8_t* data,
                                    size_t len) {
    Stm32I2cBus* self = fromIface(iface);
    if ((self == nullptr) || (self->hi2c_ == nullptr) || (data == nullptr) || (len == 0u) || (len > 0xFFFFu)) {
        return DRIVER_STATUS_EINVAL;
    }

    rtos::LockGuard lock(self->mutex_);
    if (!lock.isLocked()) {
        return DRIVER_STATUS_EBUSY;
    }

    const HAL_StatusTypeDef rc = HAL_I2C_Master_Receive(
        self->hi2c_,
        static_cast<uint16_t>(dev_addr << 1u),
        data,
        static_cast<uint16_t>(len),
        self->timeout_ms_);
    return (rc == HAL_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

driver_status_t Stm32I2cBus::memWriteCb(struct i2c_bus* iface,
                                        uint8_t dev_addr,
                                        uint8_t reg_addr,
                                        const uint8_t* data,
                                        size_t len) {
    Stm32I2cBus* self = fromIface(iface);
    if ((self == nullptr) || (self->hi2c_ == nullptr) || (data == nullptr) || (len == 0u) || (len > 0xFFFFu)) {
        return DRIVER_STATUS_EINVAL;
    }

    rtos::LockGuard lock(self->mutex_);
    if (!lock.isLocked()) {
        return DRIVER_STATUS_EBUSY;
    }

    const HAL_StatusTypeDef rc = HAL_I2C_Mem_Write(
        self->hi2c_,
        static_cast<uint16_t>(dev_addr << 1u),
        reg_addr,
        I2C_MEMADD_SIZE_8BIT,
        const_cast<uint8_t*>(data),
        static_cast<uint16_t>(len),
        self->timeout_ms_);
    return (rc == HAL_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

driver_status_t Stm32I2cBus::memReadCb(struct i2c_bus* iface,
                                       uint8_t dev_addr,
                                       uint8_t reg_addr,
                                       uint8_t* data,
                                       size_t len) {
    Stm32I2cBus* self = fromIface(iface);
    if ((self == nullptr) || (self->hi2c_ == nullptr) || (data == nullptr) || (len == 0u) || (len > 0xFFFFu)) {
        return DRIVER_STATUS_EINVAL;
    }

    rtos::LockGuard lock(self->mutex_);
    if (!lock.isLocked()) {
        return DRIVER_STATUS_EBUSY;
    }

    const HAL_StatusTypeDef rc = HAL_I2C_Mem_Read(
        self->hi2c_,
        static_cast<uint16_t>(dev_addr << 1u),
        reg_addr,
        I2C_MEMADD_SIZE_8BIT,
        data,
        static_cast<uint16_t>(len),
        self->timeout_ms_);
    return (rc == HAL_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

} // namespace bsp
