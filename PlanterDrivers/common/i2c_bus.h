/**
 * @file i2c_bus.h
 * @brief Virtual API interface for an I2C bus transport.
 *
 * Decouples Hardware Proxies from MCU-specific HAL implementations and RTOS
 * synchronization primitives (e.g. mutexes). Concrete implementations provide
 * a static const @ref i2c_bus_ops vtable and embed @ref i2c_bus.
 */

#ifndef PLANTER_DRIVERS_I2C_BUS_H_
#define PLANTER_DRIVERS_I2C_BUS_H_

#include <stddef.h>
#include <stdint.h>
#include "driver_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup VirtualInterfaces Virtual API Interfaces
 * @brief Hardware-independent contracts implemented via vtables.
 * @{
 */

struct i2c_bus;

/**
 * @brief Virtual method table for an I2C bus.
 */
struct i2c_bus_ops {
    /**
     * @brief Transmit raw bytes to a 7-bit I2C target address.
     *
     * @param iface    Pointer to the I2C bus interface instance.
     * @param dev_addr 7-bit I2C device address (unshifted).
     * @param data     Pointer to the transmit buffer.
     * @param len      Number of bytes to transmit.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*write)(struct i2c_bus *iface,
                             uint8_t dev_addr,
                             const uint8_t *data,
                             size_t len);

    /**
     * @brief Receive raw bytes from a 7-bit I2C target address.
     *
     * @param iface    Pointer to the I2C bus interface instance.
     * @param dev_addr 7-bit I2C device address (unshifted).
     * @param data     Pointer to the receive buffer.
     * @param len      Number of bytes to receive.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*read)(struct i2c_bus *iface,
                            uint8_t dev_addr,
                            uint8_t *data,
                            size_t len);

    /**
     * @brief Write bytes to an 8-bit register/memory address on an I2C device.
     *
     * @param iface    Pointer to the I2C bus interface instance.
     * @param dev_addr 7-bit I2C device address (unshifted).
     * @param reg_addr 8-bit register or command address.
     * @param data     Pointer to the data buffer to write.
     * @param len      Number of bytes to write.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*mem_write)(struct i2c_bus *iface,
                                 uint8_t dev_addr,
                                 uint8_t reg_addr,
                                 const uint8_t *data,
                                 size_t len);

    /**
     * @brief Read bytes from an 8-bit register/memory address on an I2C device.
     *
     * @param iface    Pointer to the I2C bus interface instance.
     * @param dev_addr 7-bit I2C device address (unshifted).
     * @param reg_addr 8-bit register or command address.
     * @param data     Pointer to the receive buffer.
     * @param len      Number of bytes to read.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*mem_read)(struct i2c_bus *iface,
                                uint8_t dev_addr,
                                uint8_t reg_addr,
                                uint8_t *data,
                                size_t len);
};

/**
 * @brief Base I2C bus interface handle embedded by concrete bus implementations.
 */
struct i2c_bus {
    const struct i2c_bus_ops *ops; /**< Pointer to static const vtable in Flash. */
};

/**
 * @brief Helper invoking @ref i2c_bus_ops::write with NULL validation.
 *
 * @param iface    Pointer to the I2C bus interface.
 * @param dev_addr 7-bit I2C device address.
 * @param data     Pointer to transmit buffer.
 * @param len      Number of bytes to transmit.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t i2c_bus_write(struct i2c_bus *iface,
                                            uint8_t dev_addr,
                                            const uint8_t *data,
                                            size_t len)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->write == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->write(iface, dev_addr, data, len);
}

/**
 * @brief Helper invoking @ref i2c_bus_ops::read with NULL validation.
 *
 * @param iface    Pointer to the I2C bus interface.
 * @param dev_addr 7-bit I2C device address.
 * @param data     Pointer to receive buffer.
 * @param len      Number of bytes to receive.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t i2c_bus_read(struct i2c_bus *iface,
                                           uint8_t dev_addr,
                                           uint8_t *data,
                                           size_t len)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->read == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->read(iface, dev_addr, data, len);
}

/**
 * @brief Helper invoking @ref i2c_bus_ops::mem_write with NULL validation.
 *
 * @param iface    Pointer to the I2C bus interface.
 * @param dev_addr 7-bit I2C device address.
 * @param reg_addr 8-bit register address.
 * @param data     Pointer to transmit buffer.
 * @param len      Number of bytes to write.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t i2c_bus_mem_write(struct i2c_bus *iface,
                                                uint8_t dev_addr,
                                                uint8_t reg_addr,
                                                const uint8_t *data,
                                                size_t len)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->mem_write == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->mem_write(iface, dev_addr, reg_addr, data, len);
}

/**
 * @brief Helper invoking @ref i2c_bus_ops::mem_read with NULL validation.
 *
 * @param iface    Pointer to the I2C bus interface.
 * @param dev_addr 7-bit I2C device address.
 * @param reg_addr 8-bit register address.
 * @param data     Pointer to receive buffer.
 * @param len      Number of bytes to read.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t i2c_bus_mem_read(struct i2c_bus *iface,
                                               uint8_t dev_addr,
                                               uint8_t reg_addr,
                                               uint8_t *data,
                                               size_t len)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->mem_read == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->mem_read(iface, dev_addr, reg_addr, data, len);
}

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_I2C_BUS_H_ */
