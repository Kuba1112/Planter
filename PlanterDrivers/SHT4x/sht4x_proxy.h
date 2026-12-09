/**
 * @file sht4x_proxy.h
 * @brief Non-blocking Hardware Proxy for the Sensirion SHT4x temperature and humidity sensor.
 *
 * Implements the Hardware Proxy and Object patterns in C: encapsulates I2C
 * framing, CRC-8 validation, and raw-to-presentation data conversion while
 * keeping all state inside @ref sht4x_proxy. All delays are delegated to the
 * calling RTOS task.
 */

#ifndef PLANTER_DRIVERS_SHT4X_PROXY_H_
#define PLANTER_DRIVERS_SHT4X_PROXY_H_

#include <stdbool.h>
#include <stdint.h>
#include "driver_common.h"
#include "i2c_bus.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup Sht4xDriver SHT4x Temperature & Humidity Driver
 * @brief Hardware Proxy and Virtual API Adapter for Sensirion SHT4x sensors.
 * @{
 */

/** Default 7-bit I2C address of SHT4x sensors. */
#define SHT4X_DEFAULT_I2C_ADDR  0x44u

/** Required wait time (ms) after soft reset before issuing the next command. */
#define SHT4X_RESET_DELAY_MS    10u

/**
 * @brief Repeatability / precision mode for SHT4x measurements.
 */
enum sht4x_precision {
    SHT4X_PRECISION_HIGH = 0,   /**< High repeatability (~8.3 ms conversion). */
    SHT4X_PRECISION_MEDIUM,     /**< Medium repeatability (~4.5 ms conversion). */
    SHT4X_PRECISION_LOW         /**< Low repeatability (~1.6 ms conversion). */
};

/**
 * @brief Presentation-format measurement returned by @ref sht4x_proxy.
 */
struct sht4x_data {
    int32_t temp_c_x100;  /**< Temperature in 0.01 C units (e.g. 2350 = 23.50 C). */
    uint8_t humidity_pct; /**< Relative humidity clamped to 0..100 %. */
};

/**
 * @brief Hardware Proxy context for an SHT4x sensor instance.
 *
 * @note Fields must only be read or modified through @c sht4x_proxy_* functions.
 */
struct sht4x_proxy {
    struct i2c_bus *bus;            /**< Injected I2C bus interface. */
    uint8_t i2c_address;            /**< 7-bit I2C address of the sensor. */
    enum sht4x_precision precision; /**< Configured measurement repeatability. */
    bool is_initialized;            /**< True after successful configuration/reset. */
};

/**
 * @brief Initialize an @ref sht4x_proxy instance to safe default values.
 *
 * Zeroes the context structure and sets default address and precision without
 * touching hardware. Must be followed by @ref sht4x_proxy_configure().
 *
 * @param self Pointer to the proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if @p self is NULL.
 */
driver_status_t sht4x_proxy_init(struct sht4x_proxy *self);

/**
 * @brief Configure hardware dependencies and issue a soft reset to the SHT4x.
 *
 * This function is non-blocking: the caller must wait at least
 * @ref SHT4X_RESET_DELAY_MS before calling @ref sht4x_proxy_start_measurement().
 *
 * @param self        Pointer to the proxy instance.
 * @param bus         Pointer to an initialized @ref i2c_bus interface.
 * @param i2c_address 7-bit I2C address of the SHT4x device (valid range 0x08..0x77).
 * @param precision   Desired measurement repeatability mode.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sht4x_proxy_configure(struct sht4x_proxy *self,
                                      struct i2c_bus *bus,
                                      uint8_t i2c_address,
                                      enum sht4x_precision precision);

/**
 * @brief Deinitialize the SHT4x proxy and clear its internal state.
 *
 * Attempts a soft reset if the sensor was initialized, then zeroes @p self.
 *
 * @param self Pointer to the proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sht4x_proxy_deinit(struct sht4x_proxy *self);

/**
 * @brief Trigger a single temperature and humidity measurement.
 *
 * @param self Pointer to the configured proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sht4x_proxy_start_measurement(struct sht4x_proxy *self);

/**
 * @brief Read and decode the measurement result from the SHT4x.
 *
 * Reads the 6-byte response frame, validates both CRC-8 checksums, and
 * unmarshals raw ticks into @ref sht4x_data presentation units.
 *
 * @param self Pointer to the configured proxy instance.
 * @param out  Output structure receiving decoded temperature and humidity.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_ECRC on CRC mismatch,
 *         or another error code on failure.
 */
driver_status_t sht4x_proxy_read_measurement(struct sht4x_proxy *self,
                                             struct sht4x_data *out);

/**
 * @brief Query the required conversion wait time for the configured precision.
 *
 * @param self   Pointer to the configured proxy instance.
 * @param out_ms Output pointer receiving conversion time in milliseconds.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t sht4x_proxy_get_conversion_time_ms(const struct sht4x_proxy *self,
                                                   uint32_t *out_ms);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_SHT4X_PROXY_H_ */
