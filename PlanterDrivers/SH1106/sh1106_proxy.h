/**
 * @file sh1106_proxy.h
 * @brief Hardware Proxy for the Sino Wealth SH1106 monochrome OLED controller.
 *
 * Encapsulates SH1106 I2C control bytes, initialization sequence, cursor
 * command marshaling, contrast, and power management. Higher-level text/font
 * rendering is intentionally excluded (Single Responsibility Principle).
 */

#ifndef PLANTER_DRIVERS_SH1106_PROXY_H_
#define PLANTER_DRIVERS_SH1106_PROXY_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "driver_common.h"
#include "i2c_bus.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup Sh1106Driver SH1106 OLED Display Driver
 * @brief Hardware Proxy and Virtual API Adapter for SH1106 OLED controllers.
 * @{
 */

/** Default 7-bit I2C address of the SH1106 OLED controller. */
#define SH1106_DEFAULT_I2C_ADDR 0x3Cu

/** Number of horizontal memory pages in SH1106 GDDRAM (8 pages x 8 px = 64 px). */
#define SH1106_NUM_PAGES        8u

/** Number of columns in SH1106 GDDRAM. */
#define SH1106_NUM_COLS         132u

/**
 * @brief Hardware Proxy context for an SH1106 display instance.
 *
 * @note Fields must only be accessed through @c sh1106_proxy_* functions.
 */
struct sh1106_proxy {
    struct i2c_bus *bus;  /**< Injected I2C bus interface. */
    uint8_t i2c_address;  /**< 7-bit I2C address of the display. */
    bool is_initialized;  /**< True after successful hardware configuration. */
};

/**
 * @brief Initialize an @ref sh1106_proxy instance to default values.
 *
 * Zeroes the context structure and sets the default I2C address (0x3C) without
 * accessing hardware.
 *
 * @param self Pointer to the proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if @p self is NULL.
 */
driver_status_t sh1106_proxy_init(struct sh1106_proxy *self);

/**
 * @brief Configure hardware dependencies, send init sequence, and clear GDDRAM.
 *
 * @param self        Pointer to the proxy instance.
 * @param bus         Pointer to an initialized @ref i2c_bus interface.
 * @param i2c_address 7-bit I2C address of the display (0x08..0x77).
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_configure(struct sh1106_proxy *self,
                                       struct i2c_bus *bus,
                                       uint8_t i2c_address);

/**
 * @brief Deinitialize the SH1106 proxy: put display to sleep and clear state.
 *
 * @param self Pointer to the proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_deinit(struct sh1106_proxy *self);

/**
 * @brief Send a single command byte to the SH1106 controller.
 *
 * @param self Pointer to the configured proxy instance.
 * @param cmd  Command byte.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_send_command(struct sh1106_proxy *self, uint8_t cmd);

/**
 * @brief Write one or more pixel-column bytes to SH1106 GDDRAM.
 *
 * @param self Pointer to the configured proxy instance.
 * @param data Pointer to pixel data buffer.
 * @param len  Number of bytes to write (1..@ref SH1106_NUM_COLS).
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_write_data(struct sh1106_proxy *self,
                                        const uint8_t *data,
                                        size_t len);

/**
 * @brief Clear all pages and columns of SH1106 GDDRAM to 0x00.
 *
 * @param self Pointer to the configured proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_clear(struct sh1106_proxy *self);

/**
 * @brief Set the GDDRAM write cursor to the specified page and column.
 *
 * @param self Pointer to the configured proxy instance.
 * @param page Page index (0..@ref SH1106_NUM_PAGES - 1).
 * @param col  Column index (0..@ref SH1106_NUM_COLS - 1).
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_ERANGE if out of bounds.
 */
driver_status_t sh1106_proxy_set_cursor(struct sh1106_proxy *self,
                                        uint8_t page,
                                        uint8_t col);

/**
 * @brief Set the display contrast register.
 *
 * @param self     Pointer to the configured proxy instance.
 * @param contrast Contrast value (0..255).
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_set_contrast(struct sh1106_proxy *self, uint8_t contrast);

/**
 * @brief Turn the display panel off (sleep mode).
 *
 * @param self Pointer to the configured proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_sleep(struct sh1106_proxy *self);

/**
 * @brief Turn the display panel on (normal mode).
 *
 * @param self Pointer to the configured proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sh1106_proxy_wakeup(struct sh1106_proxy *self);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_SH1106_PROXY_H_ */
