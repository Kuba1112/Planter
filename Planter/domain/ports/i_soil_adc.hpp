/**
 * @file i_soil_adc.hpp
 * @brief Hardware-independent soil moisture ADC port.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_SOIL_ADC_HPP_
#define PLANTER_DOMAIN_PORTS_I_SOIL_ADC_HPP_

#include <cstdint>

namespace domain::ports {

/** @brief Abstract capacitive soil sensor ADC interface. */
class ISoilAdc {
public:
protected:
    ~ISoilAdc() = default;

public:

    virtual uint16_t readRawFiltered() = 0;
    virtual void setWatchdogThreshold(uint16_t htr) = 0;
    virtual uint16_t watchdogThreshold() const = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_SOIL_ADC_HPP_ */
