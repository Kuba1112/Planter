/**
 * @file i_system_clock.hpp
 * @brief Hardware-independent millisecond clock and non-blocking task delay port.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_SYSTEM_CLOCK_HPP_
#define PLANTER_DOMAIN_PORTS_I_SYSTEM_CLOCK_HPP_

#include <cstdint>

namespace domain::ports {

/** @brief Abstract system tick and RTOS delay interface. */
class ISystemClock {
public:
protected:
    ~ISystemClock() = default;

public:

    virtual uint32_t nowMs() const = 0;
    virtual void delayMs(uint32_t ms) = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_SYSTEM_CLOCK_HPP_ */
