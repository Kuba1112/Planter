/**
 * @file tsl25911_adapter.h
 * @brief Non-blocking Hardware Adapter exposing @ref tsl25911_proxy through @ref light_sensor.
 */

#ifndef PLANTER_DRIVERS_TSL25911_ADAPTER_H_
#define PLANTER_DRIVERS_TSL25911_ADAPTER_H_

#include "light_sensor.h"
#include "tsl25911_proxy.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @addtogroup Tsl25911Driver
 * @{
 */

/**
 * @brief Hardware Adapter binding a @ref tsl25911_proxy to the @ref light_sensor interface.
 *
 * @note Fields must only be accessed through @c tsl25911_adapter_* functions or
 *       via the @ref light_sensor Virtual API.
 */
struct tsl25911_adapter {
    struct tsl25911_proxy *proxy; /**< Underlying TSL25911 Hardware Proxy. */
    struct light_sensor base;     /**< Embedded Virtual API interface handle. */
};

/**
 * @brief Initialize the TSL25911 Hardware Adapter and bind its Virtual API vtable.
 *
 * @param self  Pointer to the adapter instance.
 * @param proxy Pointer to a configured @ref tsl25911_proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if any argument is NULL.
 */
driver_status_t tsl25911_adapter_init(struct tsl25911_adapter *self,
                                      struct tsl25911_proxy *proxy);

/**
 * @brief Deinitialize the TSL25911 Hardware Adapter and clear its internal state.
 *
 * @param self Pointer to the adapter instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if @p self is NULL.
 */
driver_status_t tsl25911_adapter_deinit(struct tsl25911_adapter *self);

/**
 * @brief Obtain the @ref light_sensor Virtual API interface pointer for this adapter.
 *
 * @param self Pointer to the initialized adapter instance.
 * @return Pointer to the embedded @ref light_sensor interface, or NULL if @p self is NULL.
 */
struct light_sensor *tsl25911_adapter_as_light_sensor(struct tsl25911_adapter *self);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_TSL25911_ADAPTER_H_ */
