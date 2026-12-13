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
     * @brief Initialize BLE pins and restore monotonic counter from BKP registers / Flash epoch.
     */
    void init();

    /**
     * @brief Build, encrypt, and transmit a BTHome v2 packet from @p snap.
     * @param snap Telemetry values to broadcast.
     * @return true if frame was transmitted over UART DMA.
     */
    bool sendTelemetry(const TelemetrySnapshot& snap);

private:
    uint32_t nextCounterLocked();
    static uint8_t crc8(const uint8_t* data, size_t len);

    ports::IBleTransport& uart_;
    SettingsStore& settings_;
    rtos::Mutex& counter_mutex_;
    std::array<uint8_t, 16> bindkey_;
    std::array<uint8_t, 6> device_mac_;
    struct AES_CCM_ctx ccm_ctx_{};
    uint32_t counter_{0u};
    uint32_t flash_epoch_{0u};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_BTHOME_SERVICE_HPP_ */
