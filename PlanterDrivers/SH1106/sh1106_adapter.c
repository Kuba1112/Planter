/**
 * @file sh1106_adapter.c
 * @brief Implementation of the SH1106 Hardware Adapter for the @ref display Virtual API.
 */

#include "sh1106_adapter.h"
#include <string.h>

/**
 * @brief Recover and validate @ref sh1106_adapter from a @ref display interface pointer.
 *
 * @param iface Pointer to the embedded @ref display interface.
 * @return Validated adapter pointer, or NULL if @p iface or its proxy is NULL.
 */
static struct sh1106_adapter *sh1106_adapter_from_iface(struct display *iface)
{
    if (iface == NULL) {
        return NULL;
    }

    struct sh1106_adapter *self = container_of(iface, struct sh1106_adapter, base);
    if (self->proxy == NULL) {
        return NULL;
    }
    return self;
}

/**
 * @brief Virtual API @c clear implementation for @ref sh1106_adapter.
 */
static driver_status_t sh1106_adapter_clear(struct display *iface)
{
    struct sh1106_adapter *self = sh1106_adapter_from_iface(iface);
    if (self == NULL) {
        return DRIVER_STATUS_ESTATE;
    }
    return sh1106_proxy_clear(self->proxy);
}

/**
 * @brief Virtual API @c set_cursor implementation for @ref sh1106_adapter.
 */
static driver_status_t sh1106_adapter_set_cursor(struct display *iface,
                                                 uint8_t page,
                                                 uint8_t col)
{
    struct sh1106_adapter *self = sh1106_adapter_from_iface(iface);
    if (self == NULL) {
        return DRIVER_STATUS_ESTATE;
    }
    return sh1106_proxy_set_cursor(self->proxy, page, col);
}

/**
 * @brief Virtual API @c write_data implementation for @ref sh1106_adapter.
 */
static driver_status_t sh1106_adapter_write_data(struct display *iface,
                                                 const uint8_t *data,
                                                 size_t len)
{
    struct sh1106_adapter *self = sh1106_adapter_from_iface(iface);
    if (self == NULL) {
        return DRIVER_STATUS_ESTATE;
    }
    return sh1106_proxy_write_data(self->proxy, data, len);
}

/**
 * @brief Virtual API @c set_contrast implementation for @ref sh1106_adapter.
 */
static driver_status_t sh1106_adapter_set_contrast(struct display *iface, uint8_t contrast)
{
    struct sh1106_adapter *self = sh1106_adapter_from_iface(iface);
    if (self == NULL) {
        return DRIVER_STATUS_ESTATE;
    }
    return sh1106_proxy_set_contrast(self->proxy, contrast);
}

/**
 * @brief Virtual API @c sleep implementation for @ref sh1106_adapter.
 */
static driver_status_t sh1106_adapter_sleep(struct display *iface)
{
    struct sh1106_adapter *self = sh1106_adapter_from_iface(iface);
    if (self == NULL) {
        return DRIVER_STATUS_ESTATE;
    }
    return sh1106_proxy_sleep(self->proxy);
}

/**
 * @brief Virtual API @c wakeup implementation for @ref sh1106_adapter.
 */
static driver_status_t sh1106_adapter_wakeup(struct display *iface)
{
    struct sh1106_adapter *self = sh1106_adapter_from_iface(iface);
    if (self == NULL) {
        return DRIVER_STATUS_ESTATE;
    }
    return sh1106_proxy_wakeup(self->proxy);
}

/** Static vtable placed in Flash (.rodata), shared by all @ref sh1106_adapter instances. */
static const struct display_ops s_sh1106_display_ops = {
    .clear = sh1106_adapter_clear,
    .set_cursor = sh1106_adapter_set_cursor,
    .write_data = sh1106_adapter_write_data,
    .set_contrast = sh1106_adapter_set_contrast,
    .sleep = sh1106_adapter_sleep,
    .wakeup = sh1106_adapter_wakeup
};

driver_status_t sh1106_adapter_init(struct sh1106_adapter *self,
                                    struct sh1106_proxy *proxy)
{
    if ((self == NULL) || (proxy == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    self->proxy = proxy;
    self->base.ops = &s_sh1106_display_ops;
    return DRIVER_STATUS_OK;
}

driver_status_t sh1106_adapter_deinit(struct sh1106_adapter *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    return DRIVER_STATUS_OK;
}

struct display *sh1106_adapter_as_display(struct sh1106_adapter *self)
{
    if (self == NULL) {
        return NULL;
    }
    return &self->base;
}
