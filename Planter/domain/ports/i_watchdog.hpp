/**
 * @file i_watchdog.hpp
 * @brief Hardware-independent watchdog port for unit-testable supervision.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_WATCHDOG_HPP_
#define PLANTER_DOMAIN_PORTS_I_WATCHDOG_HPP_

namespace domain::ports {

/** @brief Abstract hardware watchdog interface. */
class IWatchdog {
public:
    virtual ~IWatchdog() = default;

    /** @brief Refresh (feed) the hardware watchdog counter. */
    virtual void kick() = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_WATCHDOG_HPP_ */
