/**
 * @file ble_bridge_protocol.h
 * @brief Shared bidirectional UART protocol between STM32F103 and nRF52805 BLE bridge.
 *
 * Pure C11 header compiled identically by STM32 C++20 firmware, nRF52805 Zephyr C firmware,
 * and host unit tests so framing, commands, and CRC-8 can never drift out of sync.
 *
 * Low-power handshake (SEND_BTHOME):
 *   1. STM32 enables RF_UART_PD and pulses RF_WAKEUP.
 *   2. nRF52805 boots (~10-15 ms), arms IRQ UART RX, and emits BLE_BRIDGE_READY_BYTE (0xA5).
 *   3. STM32 transmits [0xAA][CMD][LEN][PAYLOAD...][CRC8][0x55].
 *   4. nRF52805 verifies CRC8 (over CMD + LEN + PAYLOAD) and immediately replies with
 *      early ACK/NACK BEFORE starting bt_enable() and the 150 ms BLE burst.
 *   5. STM32 immediately isolates UART and returns to STOP (~20-25 ms total awake time).
 */

#ifndef PLANTER_DOMAIN_BLE_BRIDGE_PROTOCOL_H_
#define PLANTER_DOMAIN_BLE_BRIDGE_PROTOCOL_H_

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BLE_BRIDGE_READY_BYTE    0xA5u
#define BLE_BRIDGE_START_BYTE    0xAAu
#define BLE_BRIDGE_STOP_BYTE     0x55u

#define BLE_BRIDGE_HEADER_LEN    3u  /* START + CMD + LEN */
#define BLE_BRIDGE_TRAILER_LEN   2u  /* CRC8 + STOP */
#define BLE_BRIDGE_OVERHEAD_LEN  (BLE_BRIDGE_HEADER_LEN + BLE_BRIDGE_TRAILER_LEN)
#define BLE_BRIDGE_MAX_PAYLOAD   32u
#define BLE_BRIDGE_MAX_FRAME_LEN (BLE_BRIDGE_OVERHEAD_LEN + BLE_BRIDGE_MAX_PAYLOAD)

/* Commands (STM32 -> nRF52805) */
#define BLE_CMD_SEND_BTHOME      0x01u
#define BLE_CMD_GET_INFO         0x02u
#define BLE_CMD_RF_TEST          0x03u

/* Responses (nRF52805 -> STM32) */
#define BLE_RSP_ACK              0x81u
#define BLE_RSP_INFO             0x82u
#define BLE_RSP_NACK             0x8Fu

/* Status / error codes carried in ACK/NACK payload [orig_cmd, status] */
#define BLE_STATUS_OK            0x00u
#define BLE_ERR_CRC              0x01u
#define BLE_ERR_LEN              0x02u
#define BLE_ERR_UNKNOWN_CMD      0x03u
#define BLE_ERR_BT               0x04u

/* Fixed payload lengths */
#define BLE_RSP_ACK_PAYLOAD_LEN  2u  /* [orig_cmd, status] */
#define BLE_RSP_INFO_PAYLOAD_LEN 9u  /* [fw_major, fw_minor, fw_patch, mac[0..5] MSB-first] */

/* Decode return codes */
#define BLE_DECODE_OK            0
#define BLE_DECODE_ERR_ARGS      (-1)
#define BLE_DECODE_ERR_FRAMING   (-2)
#define BLE_DECODE_ERR_LEN       (-3)
#define BLE_DECODE_ERR_CRC       (-4)

typedef struct ble_bridge_frame {
    uint8_t cmd;
    uint8_t len;
    uint8_t payload[BLE_BRIDGE_MAX_PAYLOAD];
} ble_bridge_frame_t;

typedef struct ble_bridge_info {
    uint8_t fw_major;
    uint8_t fw_minor;
    uint8_t fw_patch;
    uint8_t mac[6]; /* Big-endian (MSB-first, matches BTHome v2 nonce byte order) */
} ble_bridge_info_t;

/** @brief CRC-8/SMBUS (poly 0x07, init 0x00). */
static inline uint8_t ble_bridge_crc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00u;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0u; bit < 8u; ++bit) {
            crc = ((crc & 0x80u) != 0u) ? (uint8_t)((crc << 1u) ^ 0x07u)
                                        : (uint8_t)(crc << 1u);
        }
    }
    return crc;
}

/**
 * @brief Encode a command or response frame: [0xAA][CMD][LEN][PAYLOAD...][CRC8][0x55].
 * @return Total encoded byte length (>0), or 0 on invalid arguments / insufficient buffer.
 */
static inline size_t ble_bridge_encode(uint8_t cmd,
                                       const uint8_t* payload,
                                       uint8_t payload_len,
                                       uint8_t* out_frame,
                                       size_t out_cap) {
    if ((out_frame == NULL) || (payload_len > BLE_BRIDGE_MAX_PAYLOAD)) {
        return 0u;
    }
    if ((payload_len > 0u) && (payload == NULL)) {
        return 0u;
    }
    const size_t total_len = BLE_BRIDGE_OVERHEAD_LEN + (size_t)payload_len;
    if (out_cap < total_len) {
        return 0u;
    }

    out_frame[0] = BLE_BRIDGE_START_BYTE;
    out_frame[1] = cmd;
    out_frame[2] = payload_len;
    if (payload_len > 0u) {
        memcpy(&out_frame[3], payload, payload_len);
    }
    /* CRC covers [CMD, LEN, PAYLOAD...] */
    out_frame[3u + payload_len] = ble_bridge_crc8(&out_frame[1], (size_t)payload_len + 2u);
    out_frame[4u + payload_len] = BLE_BRIDGE_STOP_BYTE;
    return total_len;
}

/**
 * @brief Decode and validate a complete frame received over UART.
 * @return BLE_DECODE_OK (0) on success, or negative BLE_DECODE_ERR_* on failure.
 */
static inline int ble_bridge_decode(const uint8_t* frame,
                                    size_t frame_len,
                                    ble_bridge_frame_t* out) {
    if ((frame == NULL) || (out == NULL)) {
        return BLE_DECODE_ERR_ARGS;
    }
    if (frame_len < BLE_BRIDGE_OVERHEAD_LEN) {
        return BLE_DECODE_ERR_LEN;
    }
    if ((frame[0] != BLE_BRIDGE_START_BYTE) || (frame[frame_len - 1u] != BLE_BRIDGE_STOP_BYTE)) {
        return BLE_DECODE_ERR_FRAMING;
    }
    const uint8_t payload_len = frame[2];
    if ((payload_len > BLE_BRIDGE_MAX_PAYLOAD) ||
        (frame_len != (BLE_BRIDGE_OVERHEAD_LEN + (size_t)payload_len))) {
        return BLE_DECODE_ERR_LEN;
    }
    const uint8_t expected_crc = ble_bridge_crc8(&frame[1], (size_t)payload_len + 2u);
    if (frame[3u + payload_len] != expected_crc) {
        return BLE_DECODE_ERR_CRC;
    }

    out->cmd = frame[1];
    out->len = payload_len;
    if (payload_len > 0u) {
        memcpy(out->payload, &frame[3], payload_len);
    }
    return BLE_DECODE_OK;
}

/**
 * @brief Parse payload of a BLE_RSP_INFO frame into @p out.
 * @return 1 if valid, 0 otherwise.
 */
static inline int ble_bridge_parse_info(const uint8_t* payload,
                                        uint8_t payload_len,
                                        ble_bridge_info_t* out) {
    if ((payload == NULL) || (out == NULL) || (payload_len != BLE_RSP_INFO_PAYLOAD_LEN)) {
        return 0;
    }
    out->fw_major = payload[0];
    out->fw_minor = payload[1];
    out->fw_patch = payload[2];
    memcpy(out->mac, &payload[3], 6u);
    return 1;
}

/**
 * @brief Return 1 if @p mac has the two MSBs set (valid BLE static random address) and is non-trivial.
 */
static inline int ble_bridge_mac_is_valid_static_random(const uint8_t mac[6]) {
    if (mac == NULL) {
        return 0;
    }
    if ((mac[0] & 0xC0u) != 0xC0u) {
        return 0;
    }
    uint8_t or_all = 0u;
    uint8_t and_all = 0xFFu;
    for (size_t i = 0u; i < 6u; ++i) {
        or_all |= mac[i];
        and_all &= mac[i];
    }
    return (or_all != 0u) && (and_all != 0xFFu);
}

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_DOMAIN_BLE_BRIDGE_PROTOCOL_H_ */
