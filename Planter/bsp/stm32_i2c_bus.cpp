/**
 * @file stm32_i2c_bus.cpp
 * @brief Implementation of @ref bsp::Stm32I2cBus with automatic I2C bus recovery and retry.
 */

#include "stm32_i2c_bus.hpp"

namespace bsp {

namespace {
constexpr uint8_t kRecoveryMaxClocks = 9u;
constexpr uint32_t kRecoveryBitSpin  = 64u;

inline void shortBusDelay() {
    for (uint32_t i = 0u; i < kRecoveryBitSpin; ++i) {
        volatile uint32_t sink = i;
        (void)sink;
    }
}
} // namespace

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

void Stm32I2cBus::recoverBus() {
    if (hi2c_ == nullptr) {
        return;
    }

    (void)HAL_I2C_DeInit(hi2c_);

    /* Bit-bang up to 9 SCL pulses on PB6/PB7 to release a slave holding SDA low,
     * followed by a clean STOP condition, then re-initialize I2C1. */
    GPIO_InitTypeDef gpio{};
    gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &gpio);

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_SET);
    shortBusDelay();

    for (uint8_t pulse = 0u; pulse < kRecoveryMaxClocks; ++pulse) {
        if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_7) == GPIO_PIN_SET) {
            break;
        }
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
        shortBusDelay();
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
        shortBusDelay();
    }

    /* Generate STOP: SDA low -> SCL high -> SDA high */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
    shortBusDelay();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
    shortBusDelay();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
    shortBusDelay();

    (void)HAL_I2C_Init(hi2c_);
    ++recovery_count_;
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

    const uint16_t addr8 = static_cast<uint16_t>(dev_addr << 1u);
    HAL_StatusTypeDef rc = HAL_I2C_Master_Transmit(
        self->hi2c_, addr8, const_cast<uint8_t*>(data), static_cast<uint16_t>(len), self->timeout_ms_);
    if (rc != HAL_OK) {
        self->recoverBus();
        rc = HAL_I2C_Master_Transmit(
            self->hi2c_, addr8, const_cast<uint8_t*>(data), static_cast<uint16_t>(len), self->timeout_ms_);
    }
    if (rc != HAL_OK) {
        ++self->error_count_;
        return DRIVER_STATUS_EIO;
    }
    return DRIVER_STATUS_OK;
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

    const uint16_t addr8 = static_cast<uint16_t>(dev_addr << 1u);
    HAL_StatusTypeDef rc = HAL_I2C_Master_Receive(
        self->hi2c_, addr8, data, static_cast<uint16_t>(len), self->timeout_ms_);
    if (rc != HAL_OK) {
        self->recoverBus();
        rc = HAL_I2C_Master_Receive(
            self->hi2c_, addr8, data, static_cast<uint16_t>(len), self->timeout_ms_);
    }
    if (rc != HAL_OK) {
        ++self->error_count_;
        return DRIVER_STATUS_EIO;
    }
    return DRIVER_STATUS_OK;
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

    const uint16_t addr8 = static_cast<uint16_t>(dev_addr << 1u);
    HAL_StatusTypeDef rc = HAL_I2C_Mem_Write(
        self->hi2c_, addr8, reg_addr, I2C_MEMADD_SIZE_8BIT,
        const_cast<uint8_t*>(data), static_cast<uint16_t>(len), self->timeout_ms_);
    if (rc != HAL_OK) {
        self->recoverBus();
        rc = HAL_I2C_Mem_Write(
            self->hi2c_, addr8, reg_addr, I2C_MEMADD_SIZE_8BIT,
            const_cast<uint8_t*>(data), static_cast<uint16_t>(len), self->timeout_ms_);
    }
    if (rc != HAL_OK) {
        ++self->error_count_;
        return DRIVER_STATUS_EIO;
    }
    return DRIVER_STATUS_OK;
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

    const uint16_t addr8 = static_cast<uint16_t>(dev_addr << 1u);
    HAL_StatusTypeDef rc = HAL_I2C_Mem_Read(
        self->hi2c_, addr8, reg_addr, I2C_MEMADD_SIZE_8BIT,
        data, static_cast<uint16_t>(len), self->timeout_ms_);
    if (rc != HAL_OK) {
        self->recoverBus();
        rc = HAL_I2C_Mem_Read(
            self->hi2c_, addr8, reg_addr, I2C_MEMADD_SIZE_8BIT,
            data, static_cast<uint16_t>(len), self->timeout_ms_);
    }
    if (rc != HAL_OK) {
        ++self->error_count_;
        return DRIVER_STATUS_EIO;
    }
    return DRIVER_STATUS_OK;
}

} // namespace bsp
