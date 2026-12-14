#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>

#include "ble_bridge_protocol.h"

namespace {

TEST(BleBridgeProtocolTest, EncodeAndDecodeRoundTripWithPayload) {
    const uint8_t payload[] = {0x41u, 0x11u, 0x22u, 0x33u, 0x44u};
    uint8_t frame[BLE_BRIDGE_MAX_FRAME_LEN]{};

    const size_t len = ble_bridge_encode(BLE_CMD_SEND_BTHOME, payload, sizeof(payload), frame, sizeof(frame));
    ASSERT_EQ(len, BLE_BRIDGE_OVERHEAD_LEN + sizeof(payload));
    EXPECT_EQ(frame[0], BLE_BRIDGE_START_BYTE);
    EXPECT_EQ(frame[1], BLE_CMD_SEND_BTHOME);
    EXPECT_EQ(frame[2], sizeof(payload));
    EXPECT_EQ(frame[len - 1u], BLE_BRIDGE_STOP_BYTE);

    ble_bridge_frame_t decoded{};
    ASSERT_EQ(ble_bridge_decode(frame, len, &decoded), BLE_DECODE_OK);
    EXPECT_EQ(decoded.cmd, BLE_CMD_SEND_BTHOME);
    EXPECT_EQ(decoded.len, sizeof(payload));
    EXPECT_EQ(std::memcmp(decoded.payload, payload, sizeof(payload)), 0);
}

TEST(BleBridgeProtocolTest, EncodeAndDecodeZeroLengthCommand) {
    uint8_t frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t len = ble_bridge_encode(BLE_CMD_GET_INFO, nullptr, 0u, frame, sizeof(frame));
    ASSERT_EQ(len, BLE_BRIDGE_OVERHEAD_LEN);

    ble_bridge_frame_t decoded{};
    ASSERT_EQ(ble_bridge_decode(frame, len, &decoded), BLE_DECODE_OK);
    EXPECT_EQ(decoded.cmd, BLE_CMD_GET_INFO);
    EXPECT_EQ(decoded.len, 0u);
}

TEST(BleBridgeProtocolTest, DecodeRejectsCorruptedCmdPayloadFramingOrLength) {
    const uint8_t payload[] = {0xAAu, 0xBBu};
    uint8_t frame[BLE_BRIDGE_MAX_FRAME_LEN]{};
    const size_t len = ble_bridge_encode(BLE_CMD_SEND_BTHOME, payload, sizeof(payload), frame, sizeof(frame));
    ASSERT_GT(len, 0u);

    ble_bridge_frame_t decoded{};

    // Corrupt CMD byte -> CRC must catch it
    uint8_t bad_cmd[BLE_BRIDGE_MAX_FRAME_LEN];
    std::memcpy(bad_cmd, frame, len);
    bad_cmd[1] ^= 0x01u;
    EXPECT_EQ(ble_bridge_decode(bad_cmd, len, &decoded), BLE_DECODE_ERR_CRC);

    // Corrupt payload byte -> CRC must catch it
    uint8_t bad_payload[BLE_BRIDGE_MAX_FRAME_LEN];
    std::memcpy(bad_payload, frame, len);
    bad_payload[3] ^= 0x80u;
    EXPECT_EQ(ble_bridge_decode(bad_payload, len, &decoded), BLE_DECODE_ERR_CRC);

    // Corrupt stop byte -> framing error
    uint8_t bad_stop[BLE_BRIDGE_MAX_FRAME_LEN];
    std::memcpy(bad_stop, frame, len);
    bad_stop[len - 1u] = 0x00u;
    EXPECT_EQ(ble_bridge_decode(bad_stop, len, &decoded), BLE_DECODE_ERR_FRAMING);

    // Truncated frame -> length error
    EXPECT_EQ(ble_bridge_decode(frame, len - 1u, &decoded), BLE_DECODE_ERR_FRAMING);
    EXPECT_EQ(ble_bridge_decode(frame, 3u, &decoded), BLE_DECODE_ERR_LEN);
}

TEST(BleBridgeProtocolTest, ParseInfoAndValidateStaticRandomMac) {
    const uint8_t info_payload[BLE_RSP_INFO_PAYLOAD_LEN] = {
        1u, 2u, 3u, 0xE8u, 0xA1u, 0xB2u, 0xC3u, 0xD4u, 0xE5u
    };
    ble_bridge_info_t info{};
    ASSERT_EQ(ble_bridge_parse_info(info_payload, sizeof(info_payload), &info), 1);
    EXPECT_EQ(info.fw_major, 1u);
    EXPECT_EQ(info.fw_minor, 2u);
    EXPECT_EQ(info.fw_patch, 3u);
    EXPECT_EQ(info.mac[0], 0xE8u);
    EXPECT_EQ(info.mac[5], 0xE5u);
    EXPECT_EQ(ble_bridge_mac_is_valid_static_random(info.mac), 1);

    const uint8_t bad_mac_bits[6] = {0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u};
    EXPECT_EQ(ble_bridge_mac_is_valid_static_random(bad_mac_bits), 0);

    const uint8_t all_ff[6] = {0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu};
    EXPECT_EQ(ble_bridge_mac_is_valid_static_random(all_ff), 0);
}

} // namespace
