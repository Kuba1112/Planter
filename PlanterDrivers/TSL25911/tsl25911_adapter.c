/**
 * @file tsl25911_adapter.c
 * @brief Implementation of the non-blocking TSL25911 Hardware Adapter for @ref light_sensor.
 */

#include "tsl25911_adapter.h"
#include <string.h>

/** Safety margin added to the TSL25911 integration cycle before reading ADC registers. */
#define TSL25911_INTEGRATION_MARGIN_MS 20u
/** Low-light raw channel threshold below which AGC steps gain up for better resolution. */
#define TSL25911_AGC_LOW_THRESHOLD     100u

static void tsl25911_adapter_update_agc(struct tsl25911_proxy *proxy,
                                        const struct tsl25911_data *data)
{
    if (data->saturated && (proxy->config.gain > TSL25911_GAIN_LOW)) {
        const enum tsl25911_gain next_gain = (enum tsl25911_gain)((uint8_t)proxy->config.gain - 1u);
        (void)tsl25911_proxy_set_gain(proxy, next_gain);
    } else if ((!data->saturated) &&
               (data->ch0 < TSL25911_AGC_LOW_THRESHOLD) &&
               (proxy->config.gain < TSL25911_GAIN_HIGH)) {
        const enum tsl25911_gain next_gain = (enum tsl25911_gain)((uint8_t)proxy->config.gain + 1u);
        (void)tsl25911_proxy_set_gain(proxy, next_gain);
    }
}

/**
 * @brief Virtual API @c start implementation for @ref tsl25911_adapter.
 *
 * Powers up the TSL25911 and returns the required integration wait time (plus
 * margin) so the calling RTOS task can delay before calling @c read.
 *
 * @param iface       Pointer to the embedded @ref light_sensor interface.
 * @param out_wait_ms Output pointer receiving wait duration in ms.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static driver_status_t tsl25911_adapter_start(struct light_sensor *iface,
                                              uint32_t *out_wait_ms)
{
    if ((iface == NULL) || (out_wait_ms == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    struct tsl25911_adapter *self = container_of(iface, struct tsl25911_adapter, base);
    if (self->proxy == NULL) {
        return DRIVER_STATUS_ESTATE;
    }

    uint32_t integration_ms = 0u;
    driver_status_t rc = tsl25911_proxy_get_integration_time_ms(self->proxy, &integration_ms);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    rc = tsl25911_proxy_enable(self->proxy);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    *out_wait_ms = integration_ms + TSL25911_INTEGRATION_MARGIN_MS;
    return DRIVER_STATUS_OK;
}

/**
 * @brief Virtual API @c read implementation for @ref tsl25911_adapter.
 *
 * Reads illuminance from the TSL25911 and powers the sensor back down to
 * conserve energy.
 *
 * @param iface Pointer to the embedded @ref light_sensor interface.
 * @param out   Output structure receiving illuminance in lux.
 * @return @ref DRIVER_STATUS_OK on success, error code otherwise.
 */
static driver_status_t tsl25911_adapter_read(struct light_sensor *iface,
                                             struct light_sensor_data *out)
{
    if ((iface == NULL) || (out == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    struct tsl25911_adapter *self = container_of(iface, struct tsl25911_adapter, base);
    if (self->proxy == NULL) {
        return DRIVER_STATUS_ESTATE;
    }

    struct tsl25911_data raw_data;
    const driver_status_t read_rc = tsl25911_proxy_read_data(self->proxy, &raw_data);
    if (read_rc == DRIVER_STATUS_OK) {
        tsl25911_adapter_update_agc(self->proxy, &raw_data);
    }
    const driver_status_t disable_rc = tsl25911_proxy_disable(self->proxy);

    if (read_rc != DRIVER_STATUS_OK) {
        return read_rc;
    }
    if (disable_rc != DRIVER_STATUS_OK) {
        return disable_rc;
    }

    out->lux = raw_data.lux;
    return DRIVER_STATUS_OK;
}

/** Static vtable placed in Flash (.rodata), shared by all @ref tsl25911_adapter instances. */
static const struct light_sensor_ops s_tsl25911_light_ops = {
    .start = tsl25911_adapter_start,
    .read = tsl25911_adapter_read
};

driver_status_t tsl25911_adapter_init(struct tsl25911_adapter *self,
                                      struct tsl25911_proxy *proxy)
{
    if ((self == NULL) || (proxy == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    self->proxy = proxy;
    self->base.ops = &s_tsl25911_light_ops;
    return DRIVER_STATUS_OK;
}

driver_status_t tsl25911_adapter_deinit(struct tsl25911_adapter *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    return DRIVER_STATUS_OK;
}

struct light_sensor *tsl25911_adapter_as_light_sensor(struct tsl25911_adapter *self)
{
    if (self == NULL) {
        return NULL;
    }
    return &self->base;
}
