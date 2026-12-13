/**
 * @file i_ble_transport.hpp
 * @brief Hardware-independent BLE frame transport and RTC backup counter port.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_BLE_TRANSPORT_HPP_
#define PLANTER_DOMAIN_PORTS_I_BLE_TRANSPORT_HPP_

#include <cstddef>
#include <cstdint>

namespace domain::ports {

/** @brief Abstract BLE transport and monotonic backup-register counter interface. */
class IBleTransport {
public:
    static constexpr size_t kMaxFrameSize = 48u;

    virtual ~IBleTransport() = default;

    virtual void init() = 0;
    virtual uint32_t readBackupCounter() const = 0;
    virtual void writeBackupCounter(uint32_t value) const = 0;
    virtual bool transmitFrame(const uint8_t* frame, size_t len) = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_BLE_TRANSPORT_HPP_ */
