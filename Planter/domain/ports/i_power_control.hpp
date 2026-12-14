/**
 * @file i_power_control.hpp
 * @brief Hardware-independent power rail and RTC counter port.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_POWER_CONTROL_HPP_
#define PLANTER_DOMAIN_PORTS_I_POWER_CONTROL_HPP_

#include <cstdint>

namespace domain::ports {

/** @brief Abstract sensor power and RTC timekeeping interface. */
class IPowerControl {
public:
protected:
    ~IPowerControl() = default;

public:

    virtual void sensorsPowerUp() = 0;
    virtual void sensorsPowerDown() = 0;
    virtual uint32_t rtcCounter() const = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_POWER_CONTROL_HPP_ */
