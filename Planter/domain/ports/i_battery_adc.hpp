/**
 * @file i_battery_adc.hpp
 * @brief Hardware-independent battery voltage and SoC port.
 */

#ifndef PLANTER_DOMAIN_PORTS_I_BATTERY_ADC_HPP_
#define PLANTER_DOMAIN_PORTS_I_BATTERY_ADC_HPP_

#include <cstdint>

namespace domain::ports {

/** @brief Abstract battery measurement interface. */
class IBatteryAdc {
public:
protected:
    ~IBatteryAdc() = default;

public:

    virtual uint16_t readVoltageCentiV() = 0;
    virtual uint8_t voltageToPercent(uint16_t voltage_centi_v) const = 0;
};

} // namespace domain::ports

#endif /* PLANTER_DOMAIN_PORTS_I_BATTERY_ADC_HPP_ */
