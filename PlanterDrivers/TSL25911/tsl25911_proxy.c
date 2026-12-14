/**
 * @file tsl25911_proxy.c
 * @brief Implementation of the AMS TSL25911 Hardware Proxy.
 */

#include "tsl25911_proxy.h"
#include <string.h>

#define TSL25911_CMD_NORMAL     0xA0u
#define TSL25911_REG_ENABLE     0x00u
#define TSL25911_REG_CONTROL    0x01u
#define TSL25911_REG_ID         0x12u
#define TSL25911_REG_C0DATAL    0x14u

#define TSL25911_DEVICE_ID      0x50u
#define TSL25911_ENABLE_PON     0x01u
#define TSL25911_ENABLE_AEN     0x02u
#define TSL25911_ENABLE_OFF     0x00u

#define TSL25911_GAIN_SHIFT     4u
#define TSL25911_RAW_FRAME_LEN  4u
#define TSL25911_LUX_NUM_SCALE  125u  /* 1000 / 408 reduced by 8 -> 125 / 51 (fits in uint32_t) */
#define TSL25911_LUX_DEN_SCALE  51u
#define TSL25911_I2C_ADDR_MIN   0x08u
#define TSL25911_I2C_ADDR_MAX   0x77u
#define TSL25911_SAT_100MS      36000u
#define TSL25911_SAT_OTHER      64000u

/* ---------- Private helpers (lookup tables, marshal, unmarshal) ---------- */

/**
 * @brief Return the gain multiplier for a given @ref tsl25911_gain setting.
 *
 * @param gain Configured gain enum.
 * @return Gain multiplier (1, 25, 428, or 9876), or 0 if invalid.
 */
static uint32_t tsl25911_gain_multiplier(enum tsl25911_gain gain)
{
    static const uint32_t k_gain_table[4] = { 1u, 25u, 428u, 9876u };

    if ((size_t)gain >= (sizeof(k_gain_table) / sizeof(k_gain_table[0]))) {
        return 0u;
    }
    return k_gain_table[(size_t)gain];
}

/**
 * @brief Return the integration duration in milliseconds for @ref tsl25911_integration_time.
 *
 * @param itime Configured integration time enum.
 * @return Integration duration in ms (100..600), or 0 if invalid.
 */
static uint32_t tsl25911_integration_ms(enum tsl25911_integration_time itime)
{
    static const uint32_t k_itime_table[6] = { 100u, 200u, 300u, 400u, 500u, 600u };

    if ((size_t)itime >= (sizeof(k_itime_table) / sizeof(k_itime_table[0]))) {
        return 0u;
    }
    return k_itime_table[(size_t)itime];
}

/**
 * @brief Marshal gain and integration time into the native TSL25911 CONTROL register byte.
 *
 * @param gain    Desired ALS gain.
 * @param itime   Desired ALS integration time.
 * @param out_reg Output pointer receiving the encoded CONTROL register byte.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL on invalid enum.
 */
static driver_status_t tsl25911_marshal_control(enum tsl25911_gain gain,
                                                enum tsl25911_integration_time itime,
                                                uint8_t *out_reg)
{
    if ((tsl25911_gain_multiplier(gain) == 0u) || (tsl25911_integration_ms(itime) == 0u)) {
        return DRIVER_STATUS_EINVAL;
    }

    *out_reg = (uint8_t)(((uint8_t)gain << TSL25911_GAIN_SHIFT) | (uint8_t)itime);
    return DRIVER_STATUS_OK;
}

/**
 * @brief Unmarshal a 4-byte ALS channel frame into @ref tsl25911_data presentation format.
 *
 * Uses fixed-point integer arithmetic matching the TSL25911 datasheet equation:
 * @c cpl = (atime_ms * again) / 408.
 *
 * @param raw 4-byte buffer [C0DATAL, C0DATAH, C1DATAL, C1DATAH].
 * @param cfg Active sensor configuration used for scaling.
 * @param out Output structure receiving channel values and lux.
 */
static void tsl25911_unmarshal_data(const uint8_t raw[TSL25911_RAW_FRAME_LEN],
                                    const struct tsl25911_config *cfg,
                                    struct tsl25911_data *out)
{
    const uint16_t ch0 = (uint16_t)(((uint16_t)raw[1] << 8u) | raw[0]);
    const uint16_t ch1 = (uint16_t)(((uint16_t)raw[3] << 8u) | raw[2]);

    out->ch0 = ch0;
    out->ch1 = ch1;

    const uint32_t atime = tsl25911_integration_ms(cfg->integration_time);
    const uint32_t again = tsl25911_gain_multiplier(cfg->gain);
    /* Max: 600 * 9876 * 125 = 740,700,000 < INT32_MAX -> exact 32-bit integer arithmetic. */
    const int32_t cpl_x1000 = (int32_t)((atime * again * TSL25911_LUX_NUM_SCALE) / TSL25911_LUX_DEN_SCALE);

    if (cpl_x1000 <= 0) {
        out->lux = 0u;
        out->saturated = false;
        return;
    }

    const uint16_t sat_limit = (cfg->integration_time == TSL25911_INT_100MS)
                                   ? TSL25911_SAT_100MS
                                   : TSL25911_SAT_OTHER;
    if ((ch0 >= sat_limit) || (ch1 >= sat_limit)) {
        out->saturated = true;
        if (cfg->gain == TSL25911_GAIN_LOW) {
            out->lux = TSL25911_SATURATED_LUX_FALLBACK;
        } else {
            int32_t sat_lux = ((int32_t)sat_limit * 1000) / cpl_x1000;
            if (sat_lux < 1) {
                sat_lux = 1;
            } else if (sat_lux > (int32_t)TSL25911_SATURATED_LUX_FALLBACK) {
                sat_lux = (int32_t)TSL25911_SATURATED_LUX_FALLBACK;
            }
            out->lux = (uint32_t)sat_lux;
        }
        return;
    }

    out->saturated = false;
    const int32_t lux1 = (((int32_t)ch0 * 1000) - ((int32_t)ch1 * 1640)) / cpl_x1000;
    const int32_t lux2 = (((int32_t)ch0 * 590) - ((int32_t)ch1 * 860)) / cpl_x1000;
    int32_t lux = (lux1 > lux2) ? lux1 : lux2;
    if (lux < 0) {
        lux = 0;
    }
    out->lux = (uint32_t)lux;
}

/* ---------- Public Hardware Proxy API ---------- */

driver_status_t tsl25911_proxy_init(struct tsl25911_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    self->config.i2c_address = TSL25911_DEFAULT_I2C_ADDR;
    self->config.gain = TSL25911_GAIN_MEDIUM;
    self->config.integration_time = TSL25911_INT_100MS;
    return DRIVER_STATUS_OK;
}

driver_status_t tsl25911_proxy_configure(struct tsl25911_proxy *self,
                                         struct i2c_bus *bus,
                                         const struct tsl25911_config *config)
{
    uint8_t control_reg = 0u;
    uint8_t device_id = 0u;

    if ((self == NULL) || (bus == NULL) || (config == NULL) ||
        (config->i2c_address < TSL25911_I2C_ADDR_MIN) ||
        (config->i2c_address > TSL25911_I2C_ADDR_MAX)) {
        return DRIVER_STATUS_EINVAL;
    }

    driver_status_t rc = tsl25911_marshal_control(config->gain,
                                                  config->integration_time,
                                                  &control_reg);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    self->bus = bus;
    self->config = *config;
    self->is_initialized = false;

    rc = i2c_bus_mem_read(self->bus,
                          self->config.i2c_address,
                          (uint8_t)(TSL25911_CMD_NORMAL | TSL25911_REG_ID),
                          &device_id,
                          1u);
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }
    if (device_id != TSL25911_DEVICE_ID) {
        return DRIVER_STATUS_EID;
    }

    rc = i2c_bus_mem_write(self->bus,
                           self->config.i2c_address,
                           (uint8_t)(TSL25911_CMD_NORMAL | TSL25911_REG_CONTROL),
                           &control_reg,
                           1u);
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }

    self->is_initialized = true;
    return DRIVER_STATUS_OK;
}

driver_status_t tsl25911_proxy_deinit(struct tsl25911_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    driver_status_t rc = DRIVER_STATUS_OK;
    if (self->is_initialized && (self->bus != NULL)) {
        rc = tsl25911_proxy_disable(self);
    }

    (void)memset(self, 0, sizeof(*self));
    return rc;
}

driver_status_t tsl25911_proxy_enable(struct tsl25911_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    const uint8_t reg_val = (uint8_t)(TSL25911_ENABLE_PON | TSL25911_ENABLE_AEN);
    const driver_status_t rc = i2c_bus_mem_write(self->bus,
                                                 self->config.i2c_address,
                                                 (uint8_t)(TSL25911_CMD_NORMAL | TSL25911_REG_ENABLE),
                                                 &reg_val,
                                                 1u);
    return (rc == DRIVER_STATUS_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

driver_status_t tsl25911_proxy_disable(struct tsl25911_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    const uint8_t reg_val = TSL25911_ENABLE_OFF;
    const driver_status_t rc = i2c_bus_mem_write(self->bus,
                                                 self->config.i2c_address,
                                                 (uint8_t)(TSL25911_CMD_NORMAL | TSL25911_REG_ENABLE),
                                                 &reg_val,
                                                 1u);
    return (rc == DRIVER_STATUS_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

driver_status_t tsl25911_proxy_read_data(struct tsl25911_proxy *self,
                                         struct tsl25911_data *out)
{
    uint8_t raw[TSL25911_RAW_FRAME_LEN];

    if ((self == NULL) || (out == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    const driver_status_t rc = i2c_bus_mem_read(self->bus,
                                                self->config.i2c_address,
                                                (uint8_t)(TSL25911_CMD_NORMAL | TSL25911_REG_C0DATAL),
                                                raw,
                                                sizeof(raw));
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }

    tsl25911_unmarshal_data(raw, &self->config, out);
    return DRIVER_STATUS_OK;
}

driver_status_t tsl25911_proxy_get_integration_time_ms(const struct tsl25911_proxy *self,
                                                       uint32_t *out_ms)
{
    if ((self == NULL) || (out_ms == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized) {
        return DRIVER_STATUS_ESTATE;
    }

    const uint32_t ms = tsl25911_integration_ms(self->config.integration_time);
    if (ms == 0u) {
        return DRIVER_STATUS_EINVAL;
    }

    *out_ms = ms;
    return DRIVER_STATUS_OK;
}

driver_status_t tsl25911_proxy_set_gain(struct tsl25911_proxy *self,
                                        enum tsl25911_gain gain)
{
    uint8_t control_reg = 0u;

    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    driver_status_t rc = tsl25911_marshal_control(gain,
                                                  self->config.integration_time,
                                                  &control_reg);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    rc = i2c_bus_mem_write(self->bus,
                           self->config.i2c_address,
                           (uint8_t)(TSL25911_CMD_NORMAL | TSL25911_REG_CONTROL),
                           &control_reg,
                           1u);
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }

    self->config.gain = gain;
    return DRIVER_STATUS_OK;
}
