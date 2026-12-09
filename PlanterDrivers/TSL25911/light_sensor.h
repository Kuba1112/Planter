/**
 * @file light_sensor.h
 * @brief Non-blocking Virtual API interface for ambient light sensors.
 *
 * Clients depend exclusively on this contract (Dependency Inversion Principle),
 * allowing concrete light sensor models (e.g. TSL25911) to be swapped without
 * modifying application code. Waiting between @ref light_sensor_start() and
 * @ref light_sensor_read() is handled by the calling RTOS task.
 */

#ifndef PLANTER_DRIVERS_LIGHT_SENSOR_H_
#define PLANTER_DRIVERS_LIGHT_SENSOR_H_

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

struct light_sensor;

/**
 * @brief Presentation-format reading returned by a light sensor.
 */
struct light_sensor_data {
    uint32_t lux; /**< Calculated ambient illuminance in lux. */
};

/**
 * @brief Virtual method table for a non-blocking ambient light sensor.
 */
struct light_sensor_ops {
    /**
     * @brief Start an integration cycle and report how long the caller must wait.
     *
     * @param iface       Pointer to the light sensor interface instance.
     * @param out_wait_ms Output pointer receiving the required wait time in ms.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*start)(struct light_sensor *iface, uint32_t *out_wait_ms);

    /**
     * @brief Read the completed illuminance measurement in lux.
     *
     * @param iface Pointer to the light sensor interface instance.
     * @param out   Output structure receiving illuminance data.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*read)(struct light_sensor *iface, struct light_sensor_data *out);
};

/**
 * @brief Base light sensor interface handle embedded by Hardware Adapters.
 */
struct light_sensor {
    const struct light_sensor_ops *ops; /**< Pointer to static const vtable in Flash. */
};

/**
 * @brief Helper invoking @ref light_sensor_ops::start with NULL validation.
 *
 * @param iface       Pointer to the light sensor interface.
 * @param out_wait_ms Output pointer receiving the required wait time in ms.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t light_sensor_start(struct light_sensor *iface,
                                                 uint32_t *out_wait_ms)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->start == NULL) ||
        (out_wait_ms == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->start(iface, out_wait_ms);
}

/**
 * @brief Helper invoking @ref light_sensor_ops::read with NULL validation.
 *
 * @param iface Pointer to the light sensor interface.
 * @param out   Output structure receiving illuminance data.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t light_sensor_read(struct light_sensor *iface,
                                                struct light_sensor_data *out)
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

#endif /* PLANTER_DRIVERS_LIGHT_SENSOR_H_ */
