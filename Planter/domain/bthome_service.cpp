/**
 * @file bthome_service.cpp
 * @brief Implementation of @ref domain::BthomeService.
 */

#include "bthome_service.hpp"
#include <cstring>
#include "aes_ccm.h"
#include "ble_bridge_protocol.h"

namespace domain {

namespace {
constexpr uint8_t kBthomeHeaderEncrypted = 0x41u;
constexpr uint8_t kBthomeIdBattery       = 0x01u;
constexpr uint8_t kBthomeIdTemp          = 0x02u;
constexpr uint8_t kBthomeIdHumidity      = 0x03u;
constexpr uint8_t kBthomeIdSoilMoisture  = 0x14u;
} // namespace

BthomeService::BthomeService(ports::IBleTransport& uart,
                             SettingsStore& settings,
                             rtos::Mutex& counter_mutex,
                             const std::array<uint8_t, 16>& bindkey,
                             const std::array<uint8_t, 6>& device_mac)
    : uart_(uart),
      settings_(settings),
      counter_mutex_(counter_mutex),
      bindkey_(bindkey),
      device_mac_(device_mac) {}

void BthomeService::setDeviceMac(const std::array<uint8_t, 6>& mac) {
    rtos::LockGuard lock(counter_mutex_);
    device_mac_ = mac;
}

void BthomeService::setBindkey(const std::array<uint8_t, 16>& bindkey) {
    rtos::LockGuard lock(counter_mutex_);
    bindkey_ = bindkey;
}

void BthomeService::setEnabled(bool enabled) {
    rtos::LockGuard lock(counter_mutex_);
    enabled_ = enabled;
}

void BthomeService::init() {
    uart_.init();

    ports::BleModuleInfo info{};
    const bool got_info = uart_.queryModuleInfo(info);

    rtos::LockGuard lock(counter_mutex_);
    if (got_info) {
        module_info_ = info;
        if (ble_bridge_mac_is_valid_static_random(info.mac.data()) != 0) {
            device_mac_ = info.mac;
        }
    }

    const uint32_t bkp_counter = uart_.readBackupCounter();
    const uint32_t flash_counter = settings_.bleEpoch();

    if ((bkp_counter > flash_counter) && (bkp_counter != 0u)) {
        counter_ = bkp_counter;
        flash_epoch_ = (flash_counter > counter_) ? flash_counter : (counter_ + kCounterEpochStep);
    } else {
        counter_ = flash_counter + kCounterEpochStep;
        flash_epoch_ = counter_ + kCounterEpochStep;
        uart_.writeBackupCounter(counter_);
        (void)settings_.updateBleEpoch(flash_epoch_);
    }
}

uint32_t BthomeService::nextCounterLocked() {
    ++counter_;
    uart_.writeBackupCounter(counter_);

    if (counter_ >= flash_epoch_) {
        flash_epoch_ = counter_ + kCounterEpochStep;
        (void)settings_.updateBleEpoch(flash_epoch_);
    }
    return counter_;
}

bool BthomeService::sendTelemetry(const TelemetrySnapshot& snap) {
    /* Hold counter_mutex_ across counter increment, encryption, and UART send so
     * concurrent callers (SensorsTask / BLETask) cannot corrupt ccm_ctx_ or emit
     * BTHome packets with out-of-order counters (rejected by HA as replay attacks). */
    rtos::LockGuard lock(counter_mutex_);
    if (!lock.isLocked() || !enabled_) {
        return false;
    }

    const uint32_t counter = nextCounterLocked();

    /* 1. Build 13-byte BTHome v2 Nonce */
    uint8_t nonce[BTHOME_NONCE_LEN]{};
    std::memcpy(&nonce[0], device_mac_.data(), device_mac_.size());
    nonce[6] = 0xD2u; /* UUID 0xFCD2 little-endian */
    nonce[7] = 0xFCu;
    nonce[8] = kBthomeHeaderEncrypted;
    nonce[9]  = static_cast<uint8_t>(counter & 0xFFu);
    nonce[10] = static_cast<uint8_t>((counter >> 8u) & 0xFFu);
    nonce[11] = static_cast<uint8_t>((counter >> 16u) & 0xFFu);
    nonce[12] = static_cast<uint8_t>((counter >> 24u) & 0xFFu);

    /* 2. Build raw sensor payload */
    uint8_t payload[16]{};
    size_t raw_len = 0u;
    payload[raw_len++] = kBthomeIdBattery;
    payload[raw_len++] = snap.battery_pct;

    const int16_t temp_i16 = static_cast<int16_t>(snap.temp_c_x100);
    payload[raw_len++] = kBthomeIdTemp;
    payload[raw_len++] = static_cast<uint8_t>(temp_i16 & 0xFF);
    payload[raw_len++] = static_cast<uint8_t>((temp_i16 >> 8) & 0xFF);

    const uint16_t air_hum_x100 = static_cast<uint16_t>(snap.air_hum_pct) * 100u;
    payload[raw_len++] = kBthomeIdHumidity;
    payload[raw_len++] = static_cast<uint8_t>(air_hum_x100 & 0xFFu);
    payload[raw_len++] = static_cast<uint8_t>((air_hum_x100 >> 8u) & 0xFFu);

    const uint16_t soil_hum_x100 = static_cast<uint16_t>(snap.soil_hum_pct) * 100u;
    payload[raw_len++] = kBthomeIdSoilMoisture;
    payload[raw_len++] = static_cast<uint8_t>(soil_hum_x100 & 0xFFu);
    payload[raw_len++] = static_cast<uint8_t>((soil_hum_x100 >> 8u) & 0xFFu);

    /* 3. Encrypt payload in-place with reentrant AES-128-CCM */
    uint8_t mic[BTHOME_MIC_LEN]{};
    AES_CCM_Encrypt(&ccm_ctx_, bindkey_.data(), nonce, payload, raw_len, mic);

    /* 4. Assemble BTHome advertisement payload */
    uint8_t adv[32]{};
    size_t adv_len = 0u;
    adv[adv_len++] = kBthomeHeaderEncrypted;
    std::memcpy(&adv[adv_len], payload, raw_len);
    adv_len += raw_len;
    adv[adv_len++] = static_cast<uint8_t>(counter & 0xFFu);
    adv[adv_len++] = static_cast<uint8_t>((counter >> 8u) & 0xFFu);
    adv[adv_len++] = static_cast<uint8_t>((counter >> 16u) & 0xFFu);
    adv[adv_len++] = static_cast<uint8_t>((counter >> 24u) & 0xFFu);
    std::memcpy(&adv[adv_len], mic, BTHOME_MIC_LEN);
    adv_len += BTHOME_MIC_LEN;

    /* 5. Wrap in bidirectional bridge frame: [0xAA][CMD=SEND_BTHOME][LEN][ADV...][CRC8][0x55] */
    uint8_t frame[ports::IBleTransport::kMaxFrameSize]{};
    const size_t frame_len = ble_bridge_encode(BLE_CMD_SEND_BTHOME,
                                               adv,
                                               static_cast<uint8_t>(adv_len),
                                               frame,
                                               sizeof(frame));
    if (frame_len == 0u) {
        return false;
    }

    return uart_.transmitFrame(frame, frame_len);
}

} // namespace domain
