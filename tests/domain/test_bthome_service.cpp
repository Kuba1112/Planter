#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include "aes.h"
#include "ble_bridge_protocol.h"
#include "bthome_service.hpp"
#include "mocks/bsp_mocks.hpp"
#include "mutex.hpp"
#include "settings.hpp"
#include "telemetry_store.hpp"

namespace {

using ::testing::_;
using ::testing::DoAll;
using ::testing::Invoke;
using ::testing::Return;
using ::testing::SaveArg;
using ::testing::SetArgReferee;

uint8_t computeCrc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00u;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = ((crc & 0x80u) != 0u) ? static_cast<uint8_t>((crc << 1u) ^ 0x07u)
                                        : static_cast<uint8_t>(crc << 1u);
        }
    }
    return crc;
}

std::vector<uint8_t> decryptBthomeCtr(const std::array<uint8_t, 16>& key,
                                      const std::array<uint8_t, 6>& mac,
                                      uint8_t header,
                                      uint32_t counter,
                                      const uint8_t* ciphertext,
                                      size_t len) {
    uint8_t nonce[13]{};
    std::memcpy(&nonce[0], mac.data(), 6u);
    nonce[6] = 0xD2u;
    nonce[7] = 0xFCu;
    nonce[8] = header;
    nonce[9]  = static_cast<uint8_t>(counter & 0xFFu);
    nonce[10] = static_cast<uint8_t>((counter >> 8u) & 0xFFu);
    nonce[11] = static_cast<uint8_t>((counter >> 16u) & 0xFFu);
    nonce[12] = static_cast<uint8_t>((counter >> 24u) & 0xFFu);

    struct AES_ctx ctx {};
    AES_init_ctx(&ctx, key.data());

    std::vector<uint8_t> plain(ciphertext, ciphertext + len);
    uint8_t a1[16]{};
    a1[0] = 0x01u;
    std::memcpy(&a1[1], nonce, 13u);
    a1[14] = 0x00u;
    a1[15] = 0x01u;
    AES_ECB_encrypt(&ctx, a1);

    for (size_t i = 0u; i < len; ++i) {
        plain[i] ^= a1[i];
    }
    return plain;
}

class BthomeServiceTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(settings_mutex_.init());
        ASSERT_TRUE(counter_mutex_.init());
    }

    static constexpr std::array<uint8_t, 16> kTestKey = {
        0x23u, 0x1Du, 0x39u, 0xC1u, 0xD7u, 0xCCu, 0x1Au, 0xB1u,
        0xAEu, 0xE2u, 0x24u, 0xCDu, 0x09u, 0x6Du, 0xB9u, 0x32u
    };
    static constexpr std::array<uint8_t, 6> kTestMac = {
        0xE8u, 0xE1u, 0xE2u, 0x01u, 0x02u, 0x03u
    };

    ::testing::NiceMock<test_mocks::MockFlashStorage> flash_{};
    ::testing::StrictMock<test_mocks::MockBleTransport> ble_{};
    rtos::Mutex settings_mutex_{};
    rtos::Mutex counter_mutex_{};
    domain::SettingsStore settings_{flash_, settings_mutex_};
    domain::BthomeService service_{ble_, settings_, counter_mutex_, kTestKey, kTestMac};
};

TEST_F(BthomeServiceTest, InitJumpsAheadWhenBackupCounterLost) {
    domain::ports::PersistedRecord stored{};
    stored.calib_min = 1400u;
    stored.calib_max = 4065u;
    stored.ble_counter_epoch = 2000u;
    EXPECT_CALL(flash_, load(_)).WillOnce(DoAll(SetArgReferee<0>(stored), Return(true)));
    settings_.load(0u);

    domain::ports::PersistedRecord saved{};
    EXPECT_CALL(ble_, init());
    EXPECT_CALL(ble_, queryModuleInfo(_)).WillOnce(Return(false));
    EXPECT_CALL(ble_, readBackupCounter()).WillOnce(Return(0u));
    // Jumps to flash_counter + 1000 = 3000, saves next epoch = 4000
    EXPECT_CALL(ble_, writeBackupCounter(3000u));
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));

    service_.init();
    EXPECT_EQ(saved.ble_counter_epoch, 4000u);
}

TEST_F(BthomeServiceTest, InitPreservesHigherBackupCounterWithoutFlashErase) {
    domain::ports::PersistedRecord stored{};
    stored.calib_min = 1400u;
    stored.calib_max = 4065u;
    stored.ble_counter_epoch = 2000u;
    EXPECT_CALL(flash_, load(_)).WillOnce(DoAll(SetArgReferee<0>(stored), Return(true)));
    settings_.load(0u);

    EXPECT_CALL(ble_, init());
    EXPECT_CALL(ble_, queryModuleInfo(_)).WillOnce(Return(false));
    EXPECT_CALL(ble_, readBackupCounter()).WillOnce(Return(2500u));
    // No writeBackupCounter or flash.save expected during init
    EXPECT_CALL(flash_, save(_)).Times(0);

    service_.init();
}

TEST_F(BthomeServiceTest, SendTelemetryBuildsValidEncryptedUartFrameIncludingNegativeTemp) {
    EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));
    settings_.load(0u);

    EXPECT_CALL(ble_, init());
    EXPECT_CALL(ble_, queryModuleInfo(_)).WillOnce(Return(false));
    EXPECT_CALL(ble_, readBackupCounter()).WillOnce(Return(0u));
    EXPECT_CALL(ble_, writeBackupCounter(1000u));
    EXPECT_CALL(flash_, save(_)).WillOnce(Return(true));
    service_.init();

    std::vector<uint8_t> captured_frame;
    EXPECT_CALL(ble_, writeBackupCounter(1001u));
    EXPECT_CALL(ble_, transmitFrame(_, _))
        .WillOnce(Invoke([&](const uint8_t* data, size_t len) {
            captured_frame.assign(data, data + len);
            return true;
        }));

    domain::TelemetrySnapshot snap{};
    snap.battery_pct = 88u;
    snap.temp_c_x100 = -525; // -5.25 C (two's complement int16)
    snap.air_hum_pct = 64u;
    snap.soil_hum_pct = 41u;

    ASSERT_TRUE(service_.sendTelemetry(snap));

    // Bridge framing: [0xAA][CMD=0x01][LEN=20][ADV...][CRC8][0x55] = 25 bytes
    ASSERT_EQ(captured_frame.size(), 25u);
    ble_bridge_frame_t decoded{};
    ASSERT_EQ(ble_bridge_decode(captured_frame.data(), captured_frame.size(), &decoded), BLE_DECODE_OK);
    EXPECT_EQ(decoded.cmd, BLE_CMD_SEND_BTHOME);
    ASSERT_EQ(decoded.len, 20u);

    const uint8_t* adv = decoded.payload;
    EXPECT_EQ(captured_frame[23], computeCrc8(&captured_frame[1], 22u));
    EXPECT_EQ(adv[0], 0x41u);

    const uint32_t pkt_counter = static_cast<uint32_t>(adv[12]) |
                                 (static_cast<uint32_t>(adv[13]) << 8u) |
                                 (static_cast<uint32_t>(adv[14]) << 16u) |
                                 (static_cast<uint32_t>(adv[15]) << 24u);
    EXPECT_EQ(pkt_counter, 1001u);

    // Decrypt ciphertext and verify exact BTHome v2 sensor object encoding
    const std::vector<uint8_t> plain = decryptBthomeCtr(kTestKey, kTestMac, adv[0], pkt_counter, &adv[1], 11u);
    ASSERT_EQ(plain.size(), 11u);
    EXPECT_EQ(plain[0], 0x01u); // Battery ID
    EXPECT_EQ(plain[1], 88u);

    EXPECT_EQ(plain[2], 0x02u); // Temperature ID (sint16, 0.01 C)
    const int16_t decoded_temp = static_cast<int16_t>(
        static_cast<uint16_t>(plain[3]) | (static_cast<uint16_t>(plain[4]) << 8u));
    EXPECT_EQ(decoded_temp, -525);

    EXPECT_EQ(plain[5], 0x03u); // Humidity ID (uint16, 0.01%)
    const uint16_t decoded_hum = static_cast<uint16_t>(plain[6]) | (static_cast<uint16_t>(plain[7]) << 8u);
    EXPECT_EQ(decoded_hum, 6400u);

    EXPECT_EQ(plain[8], 0x14u); // Soil moisture ID (uint16, 0.01%)
    const uint16_t decoded_soil = static_cast<uint16_t>(plain[9]) | (static_cast<uint16_t>(plain[10]) << 8u);
    EXPECT_EQ(decoded_soil, 4100u);
}

TEST_F(BthomeServiceTest, PersistsNextEpochToFlashWhenCounterReachesBoundary) {
    domain::ports::PersistedRecord stored{};
    stored.calib_min = 1400u;
    stored.calib_max = 4065u;
    stored.ble_counter_epoch = 2000u;
    EXPECT_CALL(flash_, load(_)).WillOnce(DoAll(SetArgReferee<0>(stored), Return(true)));
    settings_.load(0u);

    // Start 1 packet below flash_epoch boundary: bkp = 1999 (wait: bkp <= flash -> jumps to 3000, epoch 4000).
    // Use bkp = 2001 > flash(2000) -> counter_=2001, flash_epoch_=3001; or test after 1000 sends.
    EXPECT_CALL(ble_, init());
    EXPECT_CALL(ble_, queryModuleInfo(_)).WillOnce(Return(false));
    EXPECT_CALL(ble_, readBackupCounter()).WillOnce(Return(2001u));
    service_.init();

    // Send 999 packets (2002..3000) -> no flash save yet
    EXPECT_CALL(ble_, writeBackupCounter(_)).Times(1000);
    EXPECT_CALL(ble_, transmitFrame(_, _)).Times(1000).WillRepeatedly(Return(true));

    domain::ports::PersistedRecord saved{};
    // On the 1000th send (counter == 3001 == flash_epoch_), epoch must advance to 4001 and persist once
    EXPECT_CALL(flash_, save(_)).WillOnce(DoAll(SaveArg<0>(&saved), Return(true)));

    const domain::TelemetrySnapshot snap{};
    for (int i = 0; i < 1000; ++i) {
        ASSERT_TRUE(service_.sendTelemetry(snap));
    }
    EXPECT_EQ(saved.ble_counter_epoch, 4001u);
}

TEST_F(BthomeServiceTest, InitAdoptsFactoryMacReportedByNrfGetInfo) {
    EXPECT_CALL(flash_, load(_)).WillOnce(Return(false));
    settings_.load(0u);

    domain::ports::BleModuleInfo nrf_info{};
    nrf_info.fw_major = 1u;
    nrf_info.fw_minor = 1u;
    nrf_info.fw_patch = 0u;
    nrf_info.mac = {0xD4u, 0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu};

    EXPECT_CALL(ble_, init());
    EXPECT_CALL(ble_, queryModuleInfo(_)).WillOnce(DoAll(SetArgReferee<0>(nrf_info), Return(true)));
    EXPECT_CALL(ble_, readBackupCounter()).WillOnce(Return(0u));
    EXPECT_CALL(ble_, writeBackupCounter(1000u));
    EXPECT_CALL(flash_, save(_)).WillOnce(Return(true));
    service_.init();

    EXPECT_EQ(service_.deviceMac(), nrf_info.mac);
    EXPECT_EQ(service_.moduleInfo().fw_major, 1u);
    EXPECT_EQ(service_.moduleInfo().fw_minor, 1u);
}

TEST_F(BthomeServiceTest, DisabledServiceSkipsTransmissionWithoutAdvancingCounter) {
    service_.setEnabled(false);
    EXPECT_FALSE(service_.isEnabled());

    // StrictMock ble_ expects zero calls when disabled
    const domain::TelemetrySnapshot snap{};
    EXPECT_FALSE(service_.sendTelemetry(snap));
}

} // namespace
