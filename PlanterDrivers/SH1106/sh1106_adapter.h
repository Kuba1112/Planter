/**
 * @file sh1106_adapter.h
 * @brief Hardware Adapter exposing @ref sh1106_proxy through the @ref display Virtual API.
 */

#ifndef PLANTER_DRIVERS_SH1106_ADAPTER_H_
#define PLANTER_DRIVERS_SH1106_ADAPTER_H_

#include "display.h"
#include "sh1106_proxy.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @addtogroup Sh1106Driver
 * @{
 */

/**
 * @brief Hardware Adapter binding an @ref sh1106_proxy to the @ref display interface.
 *
 * @note Fields must only be accessed through @c sh1106_adapter_* functions or
 *       via the @ref display Virtual API.
 */
struct sh1106_adapter {
    struct sh1106_proxy *proxy; /**< Underlying SH1106 Hardware Proxy. */
    struct display base;        /**< Embedded Virtual API interface handle. */
};

/**
 * @brief Initialize the SH1106 Hardware Adapter and bind its Virtual API vtable.
 *
 * @param self  Pointer to the adapter instance.
 * @param proxy Pointer to a configured @ref sh1106_proxy instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if any argument is NULL.
 */
driver_status_t sh1106_adapter_init(struct sh1106_adapter *self,
                                    struct sh1106_proxy *proxy);

/**
 * @brief Deinitialize the SH1106 Hardware Adapter and clear its internal state.
 *
 * @param self Pointer to the adapter instance.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL if @p self is NULL.
 */
driver_status_t sh1106_adapter_deinit(struct sh1106_adapter *self);

/**
 * @brief Obtain the @ref display Virtual API interface pointer for this adapter.
 *
 * @param self Pointer to the initialized adapter instance.
 * @return Pointer to the embedded @ref display interface, or NULL if @p self is NULL.
 */
struct display *sh1106_adapter_as_display(struct sh1106_adapter *self);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_SH1106_ADAPTER_H_ */
