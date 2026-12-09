/**
 * @file driver_common.h
 * @brief Common status codes and helper macros for PlanterDrivers.
 *
 * Defines unified return codes and the @ref container_of macro used by
 * Virtual API adapters to recover the concrete object pointer from an
 * embedded interface struct.
 */

#ifndef PLANTER_DRIVERS_COMMON_H_
#define PLANTER_DRIVERS_COMMON_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup DriverCommon Common Driver Definitions
 * @brief Shared status codes and utility macros across all driver modules.
 * @{
 */

/**
 * @brief Unified status codes returned by Hardware Proxies and Adapters.
 */
typedef enum driver_status {
    DRIVER_STATUS_OK = 0,       /**< Operation completed successfully. */
    DRIVER_STATUS_EINVAL,       /**< Invalid argument (e.g. NULL pointer or out of range). */
    DRIVER_STATUS_ESTATE,       /**< Object is not configured or not initialized. */
    DRIVER_STATUS_EIO,          /**< Underlying bus/hardware I/O failure. */
    DRIVER_STATUS_ECRC,         /**< Data integrity (CRC) check failed. */
    DRIVER_STATUS_EID,          /**< Unexpected hardware device identifier. */
    DRIVER_STATUS_ERANGE,       /**< Computed or supplied value is out of valid range. */
    DRIVER_STATUS_EBUSY         /**< Hardware device or bus is busy. */
} driver_status_t;

/**
 * @brief Recover a pointer to the enclosing structure from a pointer to one of its members.
 *
 * Used by Virtual API implementations (Hardware Adapters) to obtain the concrete
 * @c self pointer from an interface pointer (@c iface).
 *
 * @param ptr    Pointer to the member field.
 * @param type   Type of the enclosing structure.
 * @param member Name of the member field inside @p type.
 * @return Pointer to the enclosing structure of type @p type.
 */
#define container_of(ptr, type, member) \
    ((type *)(void *)((char *)(ptr) - offsetof(type, member)))

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_COMMON_H_ */
