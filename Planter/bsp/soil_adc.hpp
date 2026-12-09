/**
 * @file soil_adc.hpp
 * @brief STM32 ADC interface for capacitive soil moisture sensor and analog watchdog.
 */

#ifndef PLANTER_BSP_SOIL_ADC_HPP_
#define PLANTER_BSP_SOIL_ADC_HPP_

#include <cstdint>
#include "main.h"
#include "power_control.hpp"

namespace bsp {

/**
 * @brief Reads filtered raw soil moisture ADC values and manages the ADC watchdog threshold.
 */
class SoilAdc {
public:
    SoilAdc(ADC_HandleTypeDef* hadc, PowerControl& power);

    /**
     * @brief Power sensor, wait 35 ms settling, average 16 ADC samples, and power down.
     * @return Filtered 12-bit ADC value (0..4095), or 0 on error.
     */
    uint16_t readRawFiltered();

    /** @brief Set the ADC analog watchdog high threshold register (HTR). */
    void setWatchdogThreshold(uint16_t htr);

    /** @return Current ADC analog watchdog high threshold register (HTR). */
    uint16_t watchdogThreshold() const;

private:
    ADC_HandleTypeDef* hadc_;
    PowerControl& power_;
};

} // namespace bsp

#endif /* PLANTER_BSP_SOIL_ADC_HPP_ */
