/**
 * @file sht4x_proxy.c
 * @brief Implementation of the non-blocking Sensirion SHT4x Hardware Proxy.
 */

#include "sht4x_proxy.h"
#include <string.h>

#define SHT4X_CMD_SOFT_RESET    0x94u
#define SHT4X_CMD_MEAS_HIGH     0xFDu
#define SHT4X_CMD_MEAS_MEDIUM   0xF6u
#define SHT4X_CMD_MEAS_LOW      0xE0u

#define SHT4X_MEAS_HIGH_MS      10u
#define SHT4X_MEAS_MEDIUM_MS    5u
#define SHT4X_MEAS_LOW_MS       2u

#define SHT4X_FRAME_LEN         6u
#define SHT4X_CRC_INIT          0xFFu
#define SHT4X_CRC_POLY          0x31u
#define SHT4X_I2C_ADDR_MIN      0x08u
#define SHT4X_I2C_ADDR_MAX      0x77u

/* ---------- Private helpers (CRC, marshal, unmarshal) ---------- */

/**
 * @brief Compute Sensirion CRC-8 (polynomial 0x31, init 0xFF) over a fixed 2-byte word.
 *
 * @param data Pointer to a 2-byte data word.
 * @return Computed 8-bit CRC value.
 */
static uint8_t sht4x_crc8_word(const uint8_t data[2])
{
    uint8_t crc = SHT4X_CRC_INIT;

    for (size_t byte_idx = 0u; byte_idx < 2u; byte_idx++) {
        crc ^= data[byte_idx];
        for (uint8_t bit = 0u; bit < 8u; bit++) {
            if ((crc & 0x80u) != 0u) {
                crc = (uint8_t)((crc << 1u) ^ SHT4X_CRC_POLY);
            } else {
                crc = (uint8_t)(crc << 1u);
            }
        }
    }

    return crc;
}

/**
 * @brief Marshal a @ref sht4x_precision enum into the native SHT4x command byte.
 *
 * @param precision Presentation-level repeatability mode.
 * @param out_cmd   Output pointer for the native I2C command byte.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EINVAL on invalid enum.
 */
static driver_status_t sht4x_marshal_measure_cmd(enum sht4x_precision precision,
                                                 uint8_t *out_cmd)
{
    switch (precision) {
        case SHT4X_PRECISION_HIGH:
            *out_cmd = SHT4X_CMD_MEAS_HIGH;
            return DRIVER_STATUS_OK;
        case SHT4X_PRECISION_MEDIUM:
            *out_cmd = SHT4X_CMD_MEAS_MEDIUM;
            return DRIVER_STATUS_OK;
        case SHT4X_PRECISION_LOW:
            *out_cmd = SHT4X_CMD_MEAS_LOW;
            return DRIVER_STATUS_OK;
        default:
            return DRIVER_STATUS_EINVAL;
    }
}

/**
 * @brief Unmarshal a verified 6-byte SHT4x frame into @ref sht4x_data presentation format.
 *
 * @param frame Raw 6-byte I2C response [T_MSB, T_LSB, T_CRC, RH_MSB, RH_LSB, RH_CRC].
 * @param out   Output structure in presentation units.
 */
static void sht4x_unmarshal(const uint8_t frame[SHT4X_FRAME_LEN],
                            struct sht4x_data *out)
{
    const uint32_t t_ticks = ((uint32_t)frame[0] << 8u) | (uint32_t)frame[1];
    const uint32_t rh_ticks = ((uint32_t)frame[3] << 8u) | (uint32_t)frame[4];

    /* T_x100 = -4500 + 17500 * S_T / 65535 (max 17500 * 65535 = 1.147e9 < UINT32_MAX) */
    out->temp_c_x100 = -4500 + (int32_t)((17500u * t_ticks) / 65535u);

    /* RH = -6 + 125 * S_RH / 65535, clamped to [0, 100] */
    int32_t rh = -6 + (int32_t)((125u * rh_ticks) / 65535u);
    if (rh > 100) {
        rh = 100;
    } else if (rh < 0) {
        rh = 0;
    }
    out->humidity_pct = (uint8_t)rh;
}

/* ---------- Public Hardware Proxy API ---------- */

driver_status_t sht4x_proxy_init(struct sht4x_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    self->i2c_address = SHT4X_DEFAULT_I2C_ADDR;
    self->precision = SHT4X_PRECISION_HIGH;
    return DRIVER_STATUS_OK;
}

driver_status_t sht4x_proxy_configure(struct sht4x_proxy *self,
                                      struct i2c_bus *bus,
                                      uint8_t i2c_address,
                                      enum sht4x_precision precision)
{
    uint8_t test_cmd = 0u;

    if ((self == NULL) || (bus == NULL) ||
        (i2c_address < SHT4X_I2C_ADDR_MIN) || (i2c_address > SHT4X_I2C_ADDR_MAX)) {
        return DRIVER_STATUS_EINVAL;
    }
    if (sht4x_marshal_measure_cmd(precision, &test_cmd) != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EINVAL;
    }

    self->bus = bus;
    self->i2c_address = i2c_address;
    self->precision = precision;
    self->is_initialized = false;

    const uint8_t reset_cmd = SHT4X_CMD_SOFT_RESET;
    const driver_status_t rc = i2c_bus_write(self->bus, self->i2c_address, &reset_cmd, 1u);
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }

    self->is_initialized = true;
    return DRIVER_STATUS_OK;
}

driver_status_t sht4x_proxy_deinit(struct sht4x_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    driver_status_t rc = DRIVER_STATUS_OK;
    if (self->is_initialized && (self->bus != NULL)) {
        const uint8_t reset_cmd = SHT4X_CMD_SOFT_RESET;
        rc = i2c_bus_write(self->bus, self->i2c_address, &reset_cmd, 1u);
    }

    (void)memset(self, 0, sizeof(*self));
    return rc;
}

driver_status_t sht4x_proxy_start_measurement(struct sht4x_proxy *self)
{
    uint8_t cmd = 0u;

    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    driver_status_t rc = sht4x_marshal_measure_cmd(self->precision, &cmd);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    rc = i2c_bus_write(self->bus, self->i2c_address, &cmd, 1u);
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }

    return DRIVER_STATUS_OK;
}

driver_status_t sht4x_proxy_read_measurement(struct sht4x_proxy *self,
                                             struct sht4x_data *out)
{
    uint8_t frame[SHT4X_FRAME_LEN];

    if ((self == NULL) || (out == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    const driver_status_t rc = i2c_bus_read(self->bus, self->i2c_address, frame, sizeof(frame));
    if (rc != DRIVER_STATUS_OK) {
        return DRIVER_STATUS_EIO;
    }

    if ((sht4x_crc8_word(&frame[0]) != frame[2]) ||
        (sht4x_crc8_word(&frame[3]) != frame[5])) {
        return DRIVER_STATUS_ECRC;
    }

    sht4x_unmarshal(frame, out);
    return DRIVER_STATUS_OK;
}

driver_status_t sht4x_proxy_get_conversion_time_ms(const struct sht4x_proxy *self,
                                                   uint32_t *out_ms)
{
    if ((self == NULL) || (out_ms == NULL)) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized) {
        return DRIVER_STATUS_ESTATE;
    }

    switch (self->precision) {
        case SHT4X_PRECISION_HIGH:
            *out_ms = SHT4X_MEAS_HIGH_MS;
            return DRIVER_STATUS_OK;
        case SHT4X_PRECISION_MEDIUM:
            *out_ms = SHT4X_MEAS_MEDIUM_MS;
            return DRIVER_STATUS_OK;
        case SHT4X_PRECISION_LOW:
            *out_ms = SHT4X_MEAS_LOW_MS;
            return DRIVER_STATUS_OK;
        default:
            return DRIVER_STATUS_EINVAL;
    }
}
