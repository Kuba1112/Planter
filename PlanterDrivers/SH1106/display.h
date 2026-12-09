/**
 * @file display.h
 * @brief Virtual API interface for monochrome page-addressed displays.
 *
 * Exposes low-level hardware display operations (clearing, cursor positioning,
 * pixel-column writes, contrast, power states) while keeping font rendering
 * and UI logic in higher application layers (Single Responsibility Principle).
 */

#ifndef PLANTER_DRIVERS_DISPLAY_H_
#define PLANTER_DRIVERS_DISPLAY_H_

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

struct display;

/**
 * @brief Virtual method table for a page-addressed monochrome display.
 */
struct display_ops {
    /**
     * @brief Clear the entire display memory to blank pixels.
     *
     * @param iface Pointer to the display interface instance.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*clear)(struct display *iface);

    /**
     * @brief Position the write cursor to a specific page and column.
     *
     * @param iface Pointer to the display interface instance.
     * @param page  Display page index (typically 0..7).
     * @param col   Column index in pixels.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*set_cursor)(struct display *iface, uint8_t page, uint8_t col);

    /**
     * @brief Write raw pixel-column bytes starting at the current cursor.
     *
     * @param iface Pointer to the display interface instance.
     * @param data  Pointer to pixel data bytes.
     * @param len   Number of bytes to write.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*write_data)(struct display *iface, const uint8_t *data, size_t len);

    /**
     * @brief Adjust display contrast level.
     *
     * @param iface    Pointer to the display interface instance.
     * @param contrast Contrast value (0..255).
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*set_contrast)(struct display *iface, uint8_t contrast);

    /**
     * @brief Put the display controller into low-power sleep mode.
     *
     * @param iface Pointer to the display interface instance.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*sleep)(struct display *iface);

    /**
     * @brief Wake the display controller from sleep mode.
     *
     * @param iface Pointer to the display interface instance.
     * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
     */
    driver_status_t (*wakeup)(struct display *iface);
};

/**
 * @brief Base display interface handle embedded by Hardware Adapters.
 */
struct display {
    const struct display_ops *ops; /**< Pointer to static const vtable in Flash. */
};

/**
 * @brief Helper invoking @ref display_ops::clear with NULL validation.
 *
 * @param iface Pointer to the display interface.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t display_clear(struct display *iface)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->clear == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->clear(iface);
}

/**
 * @brief Helper invoking @ref display_ops::set_cursor with NULL validation.
 *
 * @param iface Pointer to the display interface.
 * @param page  Display page index.
 * @param col   Column index in pixels.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t display_set_cursor(struct display *iface,
                                                 uint8_t page,
                                                 uint8_t col)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->set_cursor == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->set_cursor(iface, page, col);
}

/**
 * @brief Helper invoking @ref display_ops::write_data with NULL validation.
 *
 * @param iface Pointer to the display interface.
 * @param data  Pointer to pixel data bytes.
 * @param len   Number of bytes to write.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t display_write_data(struct display *iface,
                                                 const uint8_t *data,
                                                 size_t len)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->write_data == NULL) ||
        (data == NULL) || (len == 0u)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->write_data(iface, data, len);
}

/**
 * @brief Helper invoking @ref display_ops::set_contrast with NULL validation.
 *
 * @param iface    Pointer to the display interface.
 * @param contrast Contrast value (0..255).
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t display_set_contrast(struct display *iface, uint8_t contrast)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->set_contrast == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->set_contrast(iface, contrast);
}

/**
 * @brief Helper invoking @ref display_ops::sleep with NULL validation.
 *
 * @param iface Pointer to the display interface.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t display_sleep(struct display *iface)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->sleep == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->sleep(iface);
}

/**
 * @brief Helper invoking @ref display_ops::wakeup with NULL validation.
 *
 * @param iface Pointer to the display interface.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static inline driver_status_t display_wakeup(struct display *iface)
{
    if ((iface == NULL) || (iface->ops == NULL) || (iface->ops->wakeup == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    return iface->ops->wakeup(iface);
}

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DRIVERS_DISPLAY_H_ */
