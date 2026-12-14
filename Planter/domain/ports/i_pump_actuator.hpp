/**
 * @file i_pump_actuator.hpp
 * @brief Hardware-independent water pump actuator port.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_PUMP_ACTUATOR_HPP_
#define PLANTER_DOMAIN_PORTS_I_PUMP_ACTUATOR_HPP_

namespace domain::ports {

/** @brief Abstract water pump control interface. */
class IPumpActuator {
public:
protected:
    ~IPumpActuator() = default;

public:

    virtual void softStart() = 0;
    virtual void stop() = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_PUMP_ACTUATOR_HPP_ */
