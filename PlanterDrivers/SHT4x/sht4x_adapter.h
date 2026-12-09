/**
 * @file sht4x_adapter.h
 * @brief Non-blocking Hardware Adapter exposing @ref sht4x_proxy through @ref air_sensor.
 */

#ifndef PLANTER_DRIVERS_SHT4X_ADAPTER_H_
#define PLANTER_DRIVERS_SHT4X_ADAPTER_H_

#include "air_sensor.h"
#include "sht4x_proxy.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @addtogroup Sht4xDriver
 * @{
 */

/**
 * @brief Hardware Adapter binding an @ref sht4x_proxy to the @ref air_sensor interface.
 *
 * @note Fields must only be accessed through @c sht4x_adapter_* functions or via
 *       the @ref air_sensor Virtual API.
 */
struct sht4x_adapter {
    struct sht4x_proxy *proxy; /**< Underlying SHT4x Hardware Proxy. */
    struct air_sensor base;    /**< Embedded Virtual API interface handle. */
};

/**
 * @brief Initialize the SHT4x Hardware Adapter and bind its Virtual API vtable.
 *
 * @param self  Pointer to the adapter instance.
 * @param proxy Pointer to a configured @ref sht4x_proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if any argument is NULL.
 */
driver_status_t sht4x_adapter_init(struct sht4x_adapter *self,
                                   struct sht4x_proxy *proxy);

/**
 * @brief Deinitialize the SHT4x Hardware Adapter and clear its state.
 *
 * @param self Pointer to the adapter instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if @p self is NULL.
 */
driver_status_t sht4x_adapter_deinit(struct sht4x_adapter *self);

/**
 * @brief Obtain the @ref air_sensor Virtual API interface pointer for this adapter.
 *
 * @param self Pointer to the initialized adapter instance.
 * @return Pointer to the embedded @ref air_sensor interface, or NULL if @p self is NULL.
 */
struct air_sensor *sht4x_adapter_as_air_sensor(struct sht4x_adapter *self);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_SHT4X_ADAPTER_H_ */
