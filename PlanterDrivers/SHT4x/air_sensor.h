/**
 * @file air_sensor.h
 * @brief Non-blocking Virtual API interface for ambient air temperature and humidity sensors.
 *
 * Clients depend exclusively on this contract (Dependency Inversion Principle),
 * remaining decoupled from concrete sensor models such as SHT4x or BME280.
 * Waiting between @ref air_sensor_start() and @ref air_sensor_read() is handled
 * by the calling RTOS task (e.g. via @c osDelay()).
 */

#ifndef PLANTER_DRIVERS_AIR_SENSOR_H_
#define PLANTER_DRIVERS_AIR_SENSOR_H_

#include <stddef.h>
#include <stdint.h>
#include "driver_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @addtogroup VirtualInterfaces
 * @{
 */

struct air_sensor;

/**
 * @brief Presentation-format reading returned by an air sensor.
 */
struct air_sensor_data {
    int32_t temperature_c_x100; /**< Temperature in hundredths of a degree Celsius (e.g. 2345 = 23.45 C). */
    uint8_t humidity_pct;       /**< Relative air humidity in percent (0..100). */
};

/**
 * @brief Virtual method table for a non-blocking air sensor.
 */
struct air_sensor_ops {
    /**
     * @brief Start a measurement and report how long the caller must wait before reading.
     *
     * @param iface       Pointer to the air sensor interface instance.
     * @param out_wait_ms Output pointer receiving the required conversion wait time in ms.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*start)(struct air_sensor *iface, uint32_t *out_wait_ms);

    /**
     * @brief Read the completed measurement in presentation format.
     *
     * @param iface Pointer to the air sensor interface instance.
     * @param out   Output structure receiving temperature and humidity.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*read)(struct air_sensor *iface, struct air_sensor_data *out);
};

/**
 * @brief Base air sensor interface handle embedded by Hardware Adapters.
 */
struct air_sensor {
    const struct air_sensor_ops *ops; /**< Pointer to static const vtable in Flash. */
};

/**
 * @brief Helper invoking @ref air_sensor_ops::start with NULL validation.
 *
 * @param iface       Pointer to the air sensor interface.
 * @param out_wait_ms Output pointer receiving the required conversion wait time in ms.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t air_sensor_start(struct air_sensor *iface,
                                               uint32_t *out_wait_ms)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->start == NULL) ||
        (out_wait_ms == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->start(iface, out_wait_ms);
}

/**
 * @brief Helper invoking @ref air_sensor_ops::read with NULL validation.
 *
 * @param iface Pointer to the air sensor interface.
 * @param out   Output structure receiving measurement data.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t air_sensor_read(struct air_sensor *iface,
                                              struct air_sensor_data *out)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->read == NULL) || (out == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->read(iface, out);
}

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_AIR_SENSOR_H_ */
