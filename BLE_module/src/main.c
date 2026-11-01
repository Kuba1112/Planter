/**
 * @file    main.c
 * @brief   Zephyr firmware for Nordic nRF52805 acting as UART to BTHome BLE Broadcaster
 * @details Receives encrypted BTHome v2 frame over UART from STM32, broadcasts BLE advertisement,
 *          and sleeps in System OFF mode (0.3 uA) until next RF_WAKEUP pulse.
 */

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gap.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/poweroff.h>
#include <string.h>

#define BLE_UART_START_BYTE   0xAA
#define BLE_UART_STOP_BYTE    0x55
#define MAX_PAYLOAD_LEN       32
// Generous window for the START byte: the module is polling well before the STM32
// transmits, so the exact boot timing of either side does not have to line up.
#define UART_TIMEOUT_MS       800
// How long one telemetry burst is advertised. At a 20-25 ms interval this gives
// ~6 advertising events (each on channels 37/38/39), enough for Home Assistant
// scanners / ESPHome proxies to catch it reliably while keeping the radio-on time short.
#define ADV_BURST_MS          150

// Must be identical to BTHOME_DEVICE_MAC in the STM32 firmware (Planter/BLE/ble_bthome.c):
// the STM32 builds the AES-CCM nonce from this address and Home Assistant builds it from
// the address it actually receives the advert from. E8:.. has the two top bits set, so it
// is a valid BLE static random address. bt_addr_t stores it little-endian (reversed).
static const bt_addr_le_t bthome_addr = {
    .type = BT_ADDR_LE_RANDOM,
    .a = { .val = { 0x03, 0x02, 0x01, 0xE2, 0xE1, 0xE8 } }, // E8:E1:E2:01:02:03
};

// DeviceTree nodes
static const struct device *uart_dev = DEVICE_DT_GET(DT_NODELABEL(uart0));

#if DT_NODE_EXISTS(DT_ALIAS(wakeup_pin))
static const struct gpio_dt_spec wakeup_spec = GPIO_DT_SPEC_GET(DT_ALIAS(wakeup_pin), gpios);
#endif

#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
static const struct gpio_dt_spec indicator_spec = GPIO_DT_SPEC_GET(DT_ALIAS(indicator_led), gpios);
#endif

static uint8_t Calculate_CRC8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0x00;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

static int Read_Byte_Timeout(const struct device *dev, uint8_t *byte, uint32_t timeout_ms) {
    uint32_t start = k_uptime_get_32();
    while ((k_uptime_get_32() - start) < timeout_ms) {
        if (uart_poll_in(dev, byte) == 0) {
            return 0; // Success
        }
        // Must stay well below one byte time (~87 us at 115200 baud), otherwise
        // the poll falls behind the incoming frame and bytes are lost.
        k_busy_wait(5);
    }
    return -ETIMEDOUT;
}

static int Receive_BTHome_Frame(const struct device *dev, uint8_t *payload_out, uint8_t *len_out) {
    uint8_t b = 0;

    // 1. Wait for START byte (0xAA)
    if (Read_Byte_Timeout(dev, &b, UART_TIMEOUT_MS) != 0 || b != BLE_UART_START_BYTE) {
        return -1;
    }

    // 2. Read length
    uint8_t payload_len = 0;
    if (Read_Byte_Timeout(dev, &payload_len, 10) != 0 || payload_len == 0 || payload_len > MAX_PAYLOAD_LEN) {
        return -2;
    }

    // 3. Read payload bytes
    for (uint8_t i = 0; i < payload_len; i++) {
        if (Read_Byte_Timeout(dev, &payload_out[i], 10) != 0) {
            return -3;
        }
    }

    // 4. Read CRC8
    uint8_t received_crc = 0;
    if (Read_Byte_Timeout(dev, &received_crc, 10) != 0) {
        return -4;
    }

    // 5. Read STOP byte (0x55)
    uint8_t stop_byte = 0;
    if (Read_Byte_Timeout(dev, &stop_byte, 10) != 0 || stop_byte != BLE_UART_STOP_BYTE) {
        return -5;
    }

    // 6. Verify checksum
    uint8_t calculated_crc = Calculate_CRC8(payload_out, payload_len);
    if (received_crc != calculated_crc) {
        return -6; // CRC error
    }

    *len_out = payload_len;
    return 0;
}

int main(void) {
    // 1. Configure WAKEUP pin to wake from System OFF on rising edge (Active-High)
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

    // 2. Receive the UART telemetry frame FIRST.
    // Waking from System OFF is a full reset, so the STM32 starts transmitting only
    // a few hundred ms after its wakeup pulse. bt_enable() takes tens of ms, so it
    // must not run before the UART is being polled or the frame would be missed.
    uint8_t bthome_payload[MAX_PAYLOAD_LEN];
    uint8_t payload_len = 0;

    if (device_is_ready(uart_dev) &&
        Receive_BTHome_Frame(uart_dev, bthome_payload, &payload_len) == 0) {

        // 3. Frame received - set the fixed identity address (only possible before
        //    bt_enable()), then bring up the Bluetooth Controller & Host
        if (bt_id_create((bt_addr_le_t *)&bthome_addr, NULL) < 0 || bt_enable(NULL) != 0) {
            sys_poweroff();
            return 0;
        }

        // 4. Construct BTHome BLE Service Data buffer:
        // [UUID16 LSB (0xD2)] [UUID16 MSB (0xFC)] [BTHome Encrypted Frame (payload_len bytes)]
        uint8_t svc_data[MAX_PAYLOAD_LEN + 2];
        svc_data[0] = 0xD2; // BTHome Service UUID 0xFCD2 (little-endian)
        svc_data[1] = 0xFC;
        memcpy(&svc_data[2], bthome_payload, payload_len);

        // Legacy advertising payload is capped at 31 bytes. The BTHome service
        // data element alone takes 24, so the Flags element (optional for a
        // non-connectable beacon) is dropped to make room for a short name.
        static const char dev_name[] = "PLNT";

        struct bt_data ad[] = {
            BT_DATA(BT_DATA_SVC_DATA16, svc_data, payload_len + 2),
            BT_DATA(BT_DATA_NAME_COMPLETE, dev_name, sizeof(dev_name) - 1),
        };

        // 5. Broadcast BLE Non-connectable Advertisement on channels 37, 38, 39
        struct bt_le_adv_param adv_param = {
            .id = BT_ID_DEFAULT,
            .sid = 0,
            .secondary_max_skip = 0,
            .options = BT_LE_ADV_OPT_USE_IDENTITY,
            .interval_min = BT_GAP_ADV_FAST_INT_MIN_2, // ~20ms
            .interval_max = BT_GAP_ADV_FAST_INT_MAX_2, // ~25ms
        };

        if (bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0) == 0) {
#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
            gpio_pin_set_dt(&indicator_spec, 1); // short "packet transmitted" blink
#endif
            k_msleep(ADV_BURST_MS);
            bt_le_adv_stop();
#if DT_NODE_EXISTS(DT_ALIAS(indicator_led))
            gpio_pin_set_dt(&indicator_spec, 0);
#endif
        }
        // No bt_disable(): System OFF powers the radio down and waking up is a full
        // reset anyway. A hang in bt_disable() would leave the module unable to sleep
        // and therefore unable to ever be woken again.
    }

    // 6. Put nRF52805 into System OFF sleep (0.3 uA)
    // Next RF_WAKEUP pulse from STM32 will wake the CPU from reset vector
    sys_poweroff();

    return 0;
}
