/**
 * @file bthome_service.hpp
 * @brief Encrypted BTHome v2 telemetry encoder with replay-attack counter and UART framing.
 */

#ifndef PLANTER_DOMAIN_BTHOME_SERVICE_HPP_
#define PLANTER_DOMAIN_BTHOME_SERVICE_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include "aes_ccm.h"
#include "mutex.hpp"
#include "ports/i_ble_transport.hpp"
#include "settings.hpp"
#include "telemetry_store.hpp"

namespace domain {

/**
 * @brief Encodes, encrypts (AES-128-CCM), frames, and transmits BTHome v2 telemetry packets.
 */
class BthomeService {
public:
    static constexpr uint32_t kCounterEpochStep = 1000u;

    BthomeService(ports::IBleTransport& uart,
                  SettingsStore& settings,
                  rtos::Mutex& counter_mutex,
                  const std::array<uint8_t, 16>& bindkey,
                  const std::array<uint8_t, 6>& device_mac);

    /**
     * @brief Initialize BLE pins, query nRF52805 factory MAC via GET_INFO, and restore
     *        monotonic counter from BKP registers / Flash epoch.
     */
    void init();

    /** @brief Override device MAC used in AES-CCM nonce (e.g. from FACTORY partition). */
    void setDeviceMac(const std::array<uint8_t, 6>& mac);

    /** @brief Override 128-bit AES-CCM bindkey (loaded from FACTORY partition at boot). */
    void setBindkey(const std::array<uint8_t, 16>& bindkey);

    /** @brief Enable or inhibit BLE broadcasts (disabled in Release when unprovisioned). */
    void setEnabled(bool enabled);

    /** @return true if BLE telemetry transmission is currently enabled. */
    bool isEnabled() const { return enabled_; }

    /** @return Active 6-byte BLE MAC used for BTHome v2 nonce generation. */
    std::array<uint8_t, 6> deviceMac() const { return device_mac_; }

    /** @return Last module info returned by nRF52805 GET_INFO (zeros if unavailable). */
    ports::BleModuleInfo moduleInfo() const { return module_info_; }

    /**
     * @brief Build, encrypt, and transmit a BTHome v2 packet from @p snap.
     * @param snap Telemetry values to broadcast.
     * @return true if nRF52805 acknowledged the frame cleanly.
     */
    bool sendTelemetry(const TelemetrySnapshot& snap);

private:
    uint32_t nextCounterLocked();

    ports::IBleTransport& uart_;
    SettingsStore& settings_;
    rtos::Mutex& counter_mutex_;
    std::array<uint8_t, 16> bindkey_;
    std::array<uint8_t, 6> device_mac_;
    ports::BleModuleInfo module_info_{};
    struct AES_CCM_ctx ccm_ctx_{};
    uint32_t counter_{0u};
    uint32_t flash_epoch_{0u};
    bool enabled_{true};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_BTHOME_SERVICE_HPP_ */
