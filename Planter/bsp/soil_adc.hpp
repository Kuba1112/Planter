/**
 * @file soil_adc.hpp
 * @brief STM32 ADC interface for capacitive soil moisture sensor and analog watchdog.
 */

#ifndef PLANTER_BSP_SOIL_ADC_HPP_
#define PLANTER_BSP_SOIL_ADC_HPP_

#include <cstdint>
#include "main.h"
#include "mutex.hpp"
#include "ports/i_power_control.hpp"
#include "ports/i_soil_adc.hpp"

namespace bsp {

/**
 * @brief Reads filtered raw soil moisture ADC values and manages the ADC watchdog threshold.
 */
class SoilAdc final : public domain::ports::ISoilAdc {
public:
    SoilAdc(ADC_HandleTypeDef* hadc,
            domain::ports::IPowerControl& power,
            rtos::Mutex& adc_mutex);

    /**
     * @brief Power sensor, wait 35 ms settling, average 16 ADC samples, and power down.
     * @return Filtered 12-bit ADC value (0..4095), or 0 on error.
     */
    uint16_t readRawFiltered() override;

    /** @brief Set the ADC analog watchdog high threshold register (HTR). */
    void setWatchdogThreshold(uint16_t htr) override;

    /** @return Current ADC analog watchdog high threshold register (HTR). */
    uint16_t watchdogThreshold() const override;

private:
    ADC_HandleTypeDef* hadc_;
    domain::ports::IPowerControl& power_;
    rtos::Mutex& adc_mutex_;
};

} // namespace bsp

#endif /* PLANTER_BSP_SOIL_ADC_HPP_ */
