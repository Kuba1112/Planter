/**
 * @file    main.c
 * @brief   Zephyr firmware for Nordic nRF52805 acting as low-power UART <-> BTHome BLE Bridge
 * @details Hardware WDT (2 s, halts automatically in System OFF), interrupt-driven UART RX,
 *          low-power READY (0xA5) + early ACK handshake before BLE advertising burst, and
 *          factory-unique static random MAC derived from NRF_FICR->DEVICEADDR.
 */

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gap.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/pm/device.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/sys/ring_buffer.h>
#include <nrfx.h>
#include <string.h>

#include "ble_bridge_protocol.h"

#define NRF_FW_VERSION_MAJOR  1u
#define NRF_FW_VERSION_MINOR  1u
#define NRF_FW_VERSION_PATCH  0u

#define WDT_TIMEOUT_MS        2000u
#define UART_START_TIMEOUT_MS 350u
#define UART_BYTE_TIMEOUT_MS  20u
#define BLE_ADV_INT_MIN       0x0020u /* 20 ms (32 * 0.625 ms) */
#define BLE_ADV_INT_MAX       0x0028u /* 25 ms (40 * 0.625 ms) */
#define ADV_BURST_MS          100u    /* 4-5 full 3-channel adv events at 20-25 ms interval */

static const struct device *const uart_dev = DEVICE_DT_GET(DT_NODELABEL(uart0));
static const struct device *const wdt_dev  = DEVICE_DT_GET(DT_NODELABEL(wdt0));

#if DT_NODE_EXISTS(DT_ALIAS(wakeup_pin))
static const struct gpio_dt_spec wakeup_spec = GPIO_DT_SPEC_GET(DT_ALIAS(wakeup_pin), gpios);
#endif

#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
static const struct gpio_dt_spec indicator_spec = GPIO_DT_SPEC_GET(DT_ALIAS(indicator_led), gpios);
#endif

/* Interrupt-driven UART RX ring buffer (eliminates 100% CPU busy-wait polling) */
RING_BUF_DECLARE(rx_ring, 64u);
K_SEM_DEFINE(rx_sem, 0u, 64u);

static void uart_rx_isr(const struct device *dev, void *user_data) {
    ARG_UNUSED(user_data);

    if (!uart_irq_update(dev)) {
        return;
    }

    while (uart_irq_rx_ready(dev)) {
        uint8_t chunk[16];
        const int n = uart_fifo_read(dev, chunk, sizeof(chunk));
        if (n <= 0) {
            break;
        }
        const uint32_t put = ring_buf_put(&rx_ring, chunk, (uint32_t)n);
        for (uint32_t i = 0u; i < put; ++i) {
            k_sem_give(&rx_sem);
        }
    }
}

static int read_byte_timeout(uint8_t *out, uint32_t timeout_ms) {
    if (ring_buf_get(&rx_ring, out, 1u) == 1u) {
        return 0;
    }
    if (k_sem_take(&rx_sem, K_MSEC(timeout_ms)) != 0) {
        return -ETIMEDOUT;
    }
    return (ring_buf_get(&rx_ring, out, 1u) == 1u) ? 0 : -ETIMEDOUT;
}

static void suspend_uart(void) {
    uart_irq_rx_disable(uart_dev);
    (void)pm_device_action_run(uart_dev, PM_DEVICE_ACTION_SUSPEND);
}

static void uart_send_bytes(const uint8_t *buf, size_t len) {
    for (size_t i = 0u; i < len; ++i) {
        uart_poll_out(uart_dev, buf[i]);
    }
}

static void send_ack_or_nack(uint8_t rsp_cmd, uint8_t orig_cmd, uint8_t status) {
    const uint8_t payload[BLE_RSP_ACK_PAYLOAD_LEN] = {orig_cmd, status};
    uint8_t frame[BLE_BRIDGE_OVERHEAD_LEN + BLE_RSP_ACK_PAYLOAD_LEN];
    const size_t n = ble_bridge_encode(rsp_cmd, payload, sizeof(payload), frame, sizeof(frame));
    if (n > 0u) {
        uart_send_bytes(frame, n);
    }
}

static void derive_factory_mac(uint8_t mac_be[6], bt_addr_le_t *bt_addr) {
    /* Read factory-programmed 48-bit random ID from nRF52805 FICR. */
    const uint32_t lo = NRF_FICR->DEVICEADDR[0];
    const uint32_t hi = NRF_FICR->DEVICEADDR[1];

    /* Big-endian MSB-first (matches STM32 BTHome v2 AES-CCM nonce order).
     * Force top 2 bits = 11b per Bluetooth Core Spec for Static Random Address. */
    mac_be[0] = (uint8_t)(((hi >> 8u) & 0xFFu) | 0xC0u);
    mac_be[1] = (uint8_t)(hi & 0xFFu);
    mac_be[2] = (uint8_t)((lo >> 24u) & 0xFFu);
    mac_be[3] = (uint8_t)((lo >> 16u) & 0xFFu);
    mac_be[4] = (uint8_t)((lo >> 8u) & 0xFFu);
    mac_be[5] = (uint8_t)(lo & 0xFFu);

    /* Zephyr bt_addr_le_t stores BLE address little-endian (LSB-first). */
    bt_addr->type = BT_ADDR_LE_RANDOM;
    for (size_t i = 0u; i < 6u; ++i) {
        bt_addr->a.val[i] = mac_be[5u - i];
    }
}

static int receive_command_frame(ble_bridge_frame_t *out_frame, uint8_t *out_err_code) {
    uint8_t raw[BLE_BRIDGE_MAX_FRAME_LEN];
    uint8_t b = 0u;

    /* 1. Wait for START byte (0xAA), ignoring any leading noise byte. */
    const int64_t deadline = k_uptime_get() + UART_START_TIMEOUT_MS;
    bool got_start = false;
    while (k_uptime_get() < deadline) {
        const int64_t rem = deadline - k_uptime_get();
        if (rem <= 0) {
            break;
        }
        if (read_byte_timeout(&b, (uint32_t)rem) != 0) {
            break;
        }
        if (b == BLE_BRIDGE_START_BYTE) {
            raw[0] = b;
            got_start = true;
            break;
        }
    }
    if (!got_start) {
        *out_err_code = BLE_ERR_LEN;
        return -ETIMEDOUT;
    }

    /* 2. Read CMD and LEN */
    if ((read_byte_timeout(&raw[1], UART_BYTE_TIMEOUT_MS) != 0) ||
        (read_byte_timeout(&raw[2], UART_BYTE_TIMEOUT_MS) != 0)) {
        *out_err_code = BLE_ERR_LEN;
        return -ETIMEDOUT;
    }

    const uint8_t payload_len = raw[2];
    if (payload_len > BLE_BRIDGE_MAX_PAYLOAD) {
        *out_err_code = BLE_ERR_LEN;
        return -EMSGSIZE;
    }

    /* 3. Read PAYLOAD + CRC8 + STOP */
    const size_t tail_len = (size_t)payload_len + BLE_BRIDGE_TRAILER_LEN;
    for (size_t i = 0u; i < tail_len; ++i) {
        if (read_byte_timeout(&raw[3u + i], UART_BYTE_TIMEOUT_MS) != 0) {
            *out_err_code = BLE_ERR_LEN;
            return -ETIMEDOUT;
        }
    }

    const size_t total_len = BLE_BRIDGE_OVERHEAD_LEN + (size_t)payload_len;
    const int rc = ble_bridge_decode(raw, total_len, out_frame);
    if (rc != BLE_DECODE_OK) {
        *out_err_code = (rc == BLE_DECODE_ERR_CRC) ? BLE_ERR_CRC : BLE_ERR_LEN;
        return -EBADMSG;
    }

    *out_err_code = BLE_STATUS_OK;
    return 0;
}

static void broadcast_bthome(const bt_addr_le_t *addr,
                             const uint8_t *payload,
                             uint8_t payload_len,
                             int wdt_channel) {
    if (bt_id_create((bt_addr_le_t *)addr, NULL) < 0 || bt_enable(NULL) != 0) {
        return;
    }

    if ((wdt_channel >= 0) && device_is_ready(wdt_dev)) {
        (void)wdt_feed(wdt_dev, wdt_channel);
    }

    uint8_t svc_data[BLE_BRIDGE_MAX_PAYLOAD + 2u];
    svc_data[0] = 0xD2u; /* BTHome Service UUID 0xFCD2 (little-endian) */
    svc_data[1] = 0xFCu;
    if (payload_len > 0u) {
        memcpy(&svc_data[2], payload, payload_len);
    }

    static const char dev_name[] = "PLNT";
    struct bt_data ad[] = {
        BT_DATA(BT_DATA_SVC_DATA16, svc_data, (size_t)payload_len + 2u),
        BT_DATA(BT_DATA_NAME_COMPLETE, dev_name, sizeof(dev_name) - 1u),
    };

    struct bt_le_adv_param adv_param = {
        .id = BT_ID_DEFAULT,
        .sid = 0u,
        .secondary_max_skip = 0u,
        .options = BT_LE_ADV_OPT_USE_IDENTITY,
        .interval_min = BLE_ADV_INT_MIN, /* 20 ms */
        .interval_max = BLE_ADV_INT_MAX, /* 25 ms */
    };

    if (bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0u) == 0) {
#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
        gpio_pin_set_dt(&indicator_spec, 1);
#endif
        k_msleep(ADV_BURST_MS);
        (void)bt_le_adv_stop();
#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
        gpio_pin_set_dt(&indicator_spec, 0);
#endif
    }
}

int main(void) {
    /* 1. Arm hardware WDT (2 s): protects battery if BLE/radio ever hangs;
     *    nRF52805 WDT automatically stops in System OFF (0.3 uA preserved). */
    int wdt_channel = -1;
    if (device_is_ready(wdt_dev)) {
        const struct wdt_timeout_cfg wdt_cfg = {
            .window = {.min = 0u, .max = WDT_TIMEOUT_MS},
            .callback = NULL,
            .flags = WDT_FLAG_RESET_SOC,
        };
        wdt_channel = wdt_install_timeout(wdt_dev, &wdt_cfg);
        if (wdt_channel >= 0) {
            (void)wdt_setup(wdt_dev, WDT_OPT_PAUSE_HALTED_BY_DBG);
        }
    }

    /* 2. Configure WAKEUP pin (Active-High wake from System OFF) and LED */
#if DT_NODE_EXISTS(DT_ALIAS(wakeup_pin))
    if (device_is_ready(wakeup_spec.port)) {
        gpio_pin_configure_dt(&wakeup_spec, GPIO_INPUT);
        gpio_pin_interrupt_configure_dt(&wakeup_spec, GPIO_INT_LEVEL_HIGH);
    }
#endif

#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
    if (device_is_ready(indicator_spec.port)) {
        gpio_pin_configure_dt(&indicator_spec, GPIO_OUTPUT_INACTIVE);
    }
#endif

    uint8_t mac_be[6];
    bt_addr_le_t device_addr;
    derive_factory_mac(mac_be, &device_addr);

    /* 3. Enable interrupt-driven UART RX and signal READY (0xA5) immediately to STM32 */
    if (device_is_ready(uart_dev)) {
        ring_buf_reset(&rx_ring);
        k_sem_reset(&rx_sem);
        uart_irq_callback_set(uart_dev, uart_rx_isr);
        uart_irq_rx_enable(uart_dev);

        uart_poll_out(uart_dev, BLE_BRIDGE_READY_BYTE);

        ble_bridge_frame_t req;
        uint8_t err_code = BLE_STATUS_OK;
        const int rc = receive_command_frame(&req, &err_code);

        if (rc == 0) {
            if (req.cmd == BLE_CMD_SEND_BTHOME) {
                /* Send early ACK BEFORE starting bt_enable() + BLE burst so STM32
                 * can immediately isolate UART and return to STOP mode (~20-25 ms awake).
                 * Suspend UARTE0 immediately so HFCLK/EasyDMA does not draw ~1.3 mA
                 * during the BLE burst k_msleep(). */
                send_ack_or_nack(BLE_RSP_ACK, BLE_CMD_SEND_BTHOME, BLE_STATUS_OK);
                k_msleep(1);
                suspend_uart();

                broadcast_bthome(&device_addr, req.payload, req.len, wdt_channel);
            } else if (req.cmd == BLE_CMD_GET_INFO) {
                uint8_t info_payload[BLE_RSP_INFO_PAYLOAD_LEN];
                info_payload[0] = NRF_FW_VERSION_MAJOR;
                info_payload[1] = NRF_FW_VERSION_MINOR;
                info_payload[2] = NRF_FW_VERSION_PATCH;
                memcpy(&info_payload[3], mac_be, 6u);

                uint8_t rsp[BLE_BRIDGE_OVERHEAD_LEN + BLE_RSP_INFO_PAYLOAD_LEN];
                const size_t rsp_len = ble_bridge_encode(BLE_RSP_INFO,
                                                         info_payload,
                                                         sizeof(info_payload),
                                                         rsp,
                                                         sizeof(rsp));
                if (rsp_len > 0u) {
                    uart_send_bytes(rsp, rsp_len);
                }
                k_msleep(2);
                suspend_uart();
            } else if (req.cmd == BLE_CMD_RF_TEST) {
                send_ack_or_nack(BLE_RSP_ACK, BLE_CMD_RF_TEST, BLE_STATUS_OK);
                k_msleep(1);
                suspend_uart();

                const uint8_t dummy[1] = {0x40u};
                broadcast_bthome(&device_addr, dummy, sizeof(dummy), wdt_channel);
            } else {
                send_ack_or_nack(BLE_RSP_NACK, req.cmd, BLE_ERR_UNKNOWN_CMD);
                k_msleep(1);
                suspend_uart();
            }
        } else if (rc == -EBADMSG) {
            send_ack_or_nack(BLE_RSP_NACK, 0x00u, err_code);
            k_msleep(1);
            suspend_uart();
        } else {
            suspend_uart();
        }
    }

    /* 4. Enter System OFF deep sleep (0.3 uA; WDT halts automatically) */
    sys_poweroff();
    return 0;
}
