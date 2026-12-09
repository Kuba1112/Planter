/**
 * @file sht4x_adapter.c
 * @brief Implementation of the non-blocking SHT4x Hardware Adapter for @ref air_sensor.
 */

#include "sht4x_adapter.h"
#include <string.h>

/**
 * @brief Virtual API @c start implementation for @ref sht4x_adapter.
 *
 * Triggers a measurement on the underlying SHT4x proxy and returns the required
 * conversion wait time so the calling RTOS task can delay without blocking CPU.
 *
 * @param iface       Pointer to the embedded @ref air_sensor interface.
 * @param out_wait_ms Output pointer receiving conversion duration in ms.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static driver_status_t sht4x_adapter_start(struct air_sensor *iface,
                                           uint32_t *out_wait_ms)
{
    if ((iface == NULL) || (out_wait_ms == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    struct sht4x_adapter *self = container_of(iface, struct sht4x_adapter, base);
    if (self->proxy == NULL) {
        return DRIVER_STATUS_ESTATE;
    }

    driver_status_t rc = sht4x_proxy_get_conversion_time_ms(self->proxy, out_wait_ms);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    return sht4x_proxy_start_measurement(self->proxy);
}

/**
 * @brief Virtual API @c read implementation for @ref sht4x_adapter.
 *
 * Reads the completed SHT4x measurement and maps @ref sht4x_data to @ref air_sensor_data.
 *
 * @param iface Pointer to the embedded @ref air_sensor interface.
 * @param out   Output structure receiving temperature and humidity.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static driver_status_t sht4x_adapter_read(struct air_sensor *iface,
                                          struct air_sensor_data *out)
{
    if ((iface == NULL) || (out == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    struct sht4x_adapter *self = container_of(iface, struct sht4x_adapter, base);
    if (self->proxy == NULL) {
        return DRIVER_STATUS_ESTATE;
    }

    struct sht4x_data raw_data;
    const driver_status_t rc = sht4x_proxy_read_measurement(self->proxy, &raw_data);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    out->temperature_c_x100 = raw_data.temp_c_x100;
    out->humidity_pct = raw_data.humidity_pct;
    return DRIVER_STATUS_OK;
}

/** Static vtable placed in Flash (.rodata), shared by all @ref sht4x_adapter instances. */
static const struct air_sensor_ops s_sht4x_air_ops = {
    .start = sht4x_adapter_start,
    .read = sht4x_adapter_read
};

driver_status_t sht4x_adapter_init(struct sht4x_adapter *self,
                                   struct sht4x_proxy *proxy)
{
    if ((self == NULL) || (proxy == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    self->proxy = proxy;
    self->base.ops = &s_sht4x_air_ops;
    return DRIVER_STATUS_OK;
}

driver_status_t sht4x_adapter_deinit(struct sht4x_adapter *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    return DRIVER_STATUS_OK;
}

struct air_sensor *sht4x_adapter_as_air_sensor(struct sht4x_adapter *self)
{
    if (self == NULL) {
        return NULL;
    }
    return &self->base;
}
