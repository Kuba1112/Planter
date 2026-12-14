/**
 * @file tsl25911_proxy.h
 * @brief Hardware Proxy for the AMS TSL25911 ambient light sensor.
 *
 * Encapsulates TSL25911 register layout, command-bit framing, device ID
 * verification, gain/integration-time marshaling, and lux unmarshaling.
 */

#ifndef PLANTER_DRIVERS_TSL25911_PROXY_H_
#define PLANTER_DRIVERS_TSL25911_PROXY_H_

#include <stdbool.h>
#include <stdint.h>
#include "driver_common.h"
#include "i2c_bus.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup Tsl25911Driver TSL25911 Ambient Light Sensor Driver
 * @brief Hardware Proxy and Virtual API Adapter for AMS TSL25911 sensors.
 * @{
 */

/** Default 7-bit I2C address of the TSL25911 sensor. */
#define TSL25911_DEFAULT_I2C_ADDR 0x29u

/**
 * @brief Programmable ALS gain settings for the TSL25911.
 */
enum tsl25911_gain {
    TSL25911_GAIN_LOW = 0,  /**< Low gain (1x). */
    TSL25911_GAIN_MEDIUM,   /**< Medium gain (25x). */
    TSL25911_GAIN_HIGH,     /**< High gain (428x). */
    TSL25911_GAIN_MAX       /**< Maximum gain (9876x). */
};

/**
 * @brief Programmable ALS integration time settings for the TSL25911.
 */
enum tsl25911_integration_time {
    TSL25911_INT_100MS = 0, /**< 100 ms integration cycle. */
    TSL25911_INT_200MS,     /**< 200 ms integration cycle. */
    TSL25911_INT_300MS,     /**< 300 ms integration cycle. */
    TSL25911_INT_400MS,     /**< 400 ms integration cycle. */
    TSL25911_INT_500MS,     /**< 500 ms integration cycle. */
    TSL25911_INT_600MS      /**< 600 ms integration cycle. */
};

/**
 * @brief Configuration parameters for @ref tsl25911_proxy_configure().
 */
struct tsl25911_config {
    uint8_t i2c_address;                             /**< 7-bit I2C address (0x08..0x77). */
    enum tsl25911_gain gain;                         /**< ALS gain setting. */
    enum tsl25911_integration_time integration_time; /**< ALS integration time. */
};

/** Fallback lux reported when saturated even at minimum gain (direct sunlight). */
#define TSL25911_SATURATED_LUX_FALLBACK 88000u

/**
 * @brief Presentation-format reading returned by @ref tsl25911_proxy.
 */
struct tsl25911_data {
    uint16_t ch0;   /**< Full-spectrum (visible + IR) ADC channel count. */
    uint16_t ch1;   /**< Infrared-only ADC channel count. */
    uint32_t lux;   /**< Calculated ambient illuminance in lux. */
    bool saturated; /**< True if either ADC channel reached hardware saturation. */
};

/**
 * @brief Hardware Proxy context for a TSL25911 sensor instance.
 *
 * @note Fields must only be accessed through @c tsl25911_proxy_* functions.
 */
struct tsl25911_proxy {
    struct i2c_bus *bus;           /**< Injected I2C bus interface. */
    struct tsl25911_config config; /**< Active hardware configuration. */
    bool is_initialized;           /**< True after ID check and register setup. */
};

/**
 * @brief Initialize a @ref tsl25911_proxy instance to default values.
 *
 * Zeroes the structure and populates default address (0x29), medium gain, and
 * 100 ms integration time without performing I2C traffic.
 *
 * @param self Pointer to the proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if @p self is NULL.
 */
driver_status_t tsl25911_proxy_init(struct tsl25911_proxy *self);

/**
 * @brief Configure the TSL25911 hardware, verify device ID, and write CONTROL.
 *
 * @param self   Pointer to the proxy instance.
 * @param bus    Pointer to an initialized @ref i2c_bus interface.
 * @param config Pointer to the desired @ref tsl25911_config settings.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EID on ID mismatch,
 *         or another error code on failure.
 */
driver_status_t tsl25911_proxy_configure(struct tsl25911_proxy *self,
                                         struct i2c_bus *bus,
                                         const struct tsl25911_config *config);

/**
 * @brief Deinitialize the proxy: power down the sensor and clear internal state.
 *
 * @param self Pointer to the proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t tsl25911_proxy_deinit(struct tsl25911_proxy *self);

/**
 * @brief Power on the TSL25911 oscillator and enable ALS measurements.
 *
 * @param self Pointer to the configured proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t tsl25911_proxy_enable(struct tsl25911_proxy *self);

/**
 * @brief Power off the TSL25911 oscillator and disable ALS measurements.
 *
 * @param self Pointer to the configured proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t tsl25911_proxy_disable(struct tsl25911_proxy *self);

/**
 * @brief Read raw ALS channels from the TSL25911 and unmarshal them to lux.
 *
 * @param self Pointer to the configured proxy instance.
 * @param out  Output structure receiving channel counts and computed lux.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t tsl25911_proxy_read_data(struct tsl25911_proxy *self,
                                         struct tsl25911_data *out);

/**
 * @brief Query the configured integration time in milliseconds.
 *
 * @param self   Pointer to the configured proxy instance.
 * @param out_ms Output pointer receiving the integration duration in ms.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t tsl25911_proxy_get_integration_time_ms(const struct tsl25911_proxy *self,
                                                       uint32_t *out_ms);

/**
 * @brief Update the ALS programmable gain register at runtime (used by AGC).
 *
 * @param self Pointer to the configured proxy instance.
 * @param gain New gain setting.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
driver_status_t tsl25911_proxy_set_gain(struct tsl25911_proxy *self,
                                        enum tsl25911_gain gain);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_TSL25911_PROXY_H_ */
