/**
 * @file sh1106_proxy.c
 * @brief Implementation of the SH1106 OLED Hardware Proxy.
 */

#include "sh1106_proxy.h"
#include <string.h>

#define SH1106_CTRL_CMD         0x00u
#define SH1106_CTRL_DATA        0x40u

#define SH1106_CMD_DISP_OFF     0xAEu
#define SH1106_CMD_DISP_ON      0xAFu
#define SH1106_CMD_SET_CONTRAST 0x81u
#define SH1106_CMD_PAGE_BASE    0xB0u
#define SH1106_CMD_COL_LOW_BASE 0x00u
#define SH1106_CMD_COL_HI_BASE  0x10u

#define SH1106_I2C_ADDR_MIN     0x08u
#define SH1106_I2C_ADDR_MAX     0x77u

/* ---------- Private helpers (marshal and Flash-resident constants) ---------- */

/**
 * @brief Marshal page and column coordinates into the 3-byte SH1106 cursor command sequence.
 *
 * @param page     Page index (0..7).
 * @param col      Column index (0..131).
 * @param out_cmds Output 3-byte command array.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_ERANGE if out of bounds.
 */
static driver_status_t sh1106_marshal_cursor(uint8_t page,
                                             uint8_t col,
                                             uint8_t out_cmds[3])
{
    if ((page >= SH1106_NUM_PAGES) || (col >= SH1106_NUM_COLS)) {
        return DRIVER_STATUS_ERANGE;
    }

    out_cmds[0] = (uint8_t)(SH1106_CMD_PAGE_BASE + page);
    out_cmds[1] = (uint8_t)(SH1106_CMD_COL_LOW_BASE | (col & 0x0Fu));
    out_cmds[2] = (uint8_t)(SH1106_CMD_COL_HI_BASE | ((col >> 4u) & 0x0Fu));
    return DRIVER_STATUS_OK;
}

/**
 * @brief Transmit a single command byte without checking @c is_initialized (used during setup).
 *
 * @param self Pointer to the proxy instance (bus must be non-NULL).
 * @param cmd  Command byte to send.
 * @return @ref DRIVER_STATUS_OK on success, @ref DRIVER_STATUS_EIO on bus failure.
 */
static driver_status_t sh1106_write_cmd_raw(struct sh1106_proxy *self, uint8_t cmd)
{
    const driver_status_t rc = i2c_bus_mem_write(self->bus,
                                                 self->i2c_address,
                                                 SH1106_CTRL_CMD,
                                                 &cmd,
                                                 1u);
    return (rc == DRIVER_STATUS_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

/* ---------- Public Hardware Proxy API ---------- */

driver_status_t sh1106_proxy_init(struct sh1106_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    (void)memset(self, 0, sizeof(*self));
    self->i2c_address = SH1106_DEFAULT_I2C_ADDR;
    return DRIVER_STATUS_OK;
}

driver_status_t sh1106_proxy_configure(struct sh1106_proxy *self,
                                       struct i2c_bus *bus,
                                       uint8_t i2c_address)
{
    static const uint8_t k_init_sequence[] = {
        0xAEu,        /* Display OFF */
        0xA8u, 0x3Fu, /* Multiplex ratio: 64 */
        0xD3u, 0x00u, /* Display offset: 0 */
        0x40u,        /* Display start line: 0 */
        0xA1u,        /* Segment remap */
        0xC8u,        /* COM output scan direction remapped */
        0xDAu, 0x12u, /* COM pins hardware config */
        0x81u, 0x20u, /* Contrast */
        0xA4u,        /* Entire display ON follows RAM */
        0xA6u,        /* Normal display (not inverted) */
        0xD5u, 0x50u, /* Oscillator frequency */
        0xADu, 0x8Bu, /* DC-DC control mode ON */
        0xAFu         /* Display ON */
    };

    if ((self == NULL) || (bus == NULL) ||
        (i2c_address < SH1106_I2C_ADDR_MIN) || (i2c_address > SH1106_I2C_ADDR_MAX)) {
        return DRIVER_STATUS_EINVAL;
    }

    self->bus = bus;
    self->i2c_address = i2c_address;
    self->is_initialized = false;

    for (size_t i = 0u; i < sizeof(k_init_sequence); i++) {
        const driver_status_t rc = sh1106_write_cmd_raw(self, k_init_sequence[i]);
        if (rc != DRIVER_STATUS_OK) {
            return rc;
        }
    }

    self->is_initialized = true;
    const driver_status_t clear_rc = sh1106_proxy_clear(self);
    if (clear_rc != DRIVER_STATUS_OK) {
        self->is_initialized = false;
        return clear_rc;
    }

    return DRIVER_STATUS_OK;
}

driver_status_t sh1106_proxy_deinit(struct sh1106_proxy *self)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }

    driver_status_t rc = DRIVER_STATUS_OK;
    if (self->is_initialized && (self->bus != NULL)) {
        rc = sh1106_proxy_sleep(self);
    }

    (void)memset(self, 0, sizeof(*self));
    return rc;
}

driver_status_t sh1106_proxy_send_command(struct sh1106_proxy *self, uint8_t cmd)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    return sh1106_write_cmd_raw(self, cmd);
}

driver_status_t sh1106_proxy_write_data(struct sh1106_proxy *self,
                                        const uint8_t *data,
                                        size_t len)
{
    if ((self == NULL) || (data == NULL) || (len == 0u) || (len > SH1106_NUM_COLS)) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    const driver_status_t rc = i2c_bus_mem_write(self->bus,
                                                 self->i2c_address,
                                                 SH1106_CTRL_DATA,
                                                 data,
                                                 len);
    return (rc == DRIVER_STATUS_OK) ? DRIVER_STATUS_OK : DRIVER_STATUS_EIO;
}

driver_status_t sh1106_proxy_clear(struct sh1106_proxy *self)
{
    uint8_t zero_page[SH1106_NUM_COLS];

    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    (void)memset(zero_page, 0, sizeof(zero_page));
    for (uint8_t page = 0u; page < SH1106_NUM_PAGES; page++) {
        driver_status_t rc = sh1106_proxy_set_cursor(self, page, 0u);
        if (rc != DRIVER_STATUS_OK) {
            return rc;
        }
        rc = sh1106_proxy_write_data(self, zero_page, sizeof(zero_page));
        if (rc != DRIVER_STATUS_OK) {
            return rc;
        }
    }

    return DRIVER_STATUS_OK;
}

driver_status_t sh1106_proxy_set_cursor(struct sh1106_proxy *self,
                                        uint8_t page,
                                        uint8_t col)
{
    uint8_t cmds[3];

    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    driver_status_t rc = sh1106_marshal_cursor(page, col, cmds);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }

    for (size_t i = 0u; i < sizeof(cmds); i++) {
        rc = sh1106_write_cmd_raw(self, cmds[i]);
        if (rc != DRIVER_STATUS_OK) {
            return rc;
        }
    }

    return DRIVER_STATUS_OK;
}

driver_status_t sh1106_proxy_set_contrast(struct sh1106_proxy *self, uint8_t contrast)
{
    if (self == NULL) {
        return DRIVER_STATUS_EINVAL;
    }
    if (!self->is_initialized || (self->bus == NULL)) {
        return DRIVER_STATUS_ESTATE;
    }

    driver_status_t rc = sh1106_write_cmd_raw(self, SH1106_CMD_SET_CONTRAST);
    if (rc != DRIVER_STATUS_OK) {
        return rc;
    }
    return sh1106_write_cmd_raw(self, contrast);
}

driver_status_t sh1106_proxy_sleep(struct sh1106_proxy *self)
{
    return sh1106_proxy_send_command(self, SH1106_CMD_DISP_OFF);
}

driver_status_t sh1106_proxy_wakeup(struct sh1106_proxy *self)
{
    return sh1106_proxy_send_command(self, SH1106_CMD_DISP_ON);
}
