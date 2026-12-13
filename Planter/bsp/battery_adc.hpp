/**
 * @file battery_adc.hpp
 * @brief VDDA-independent Li-Po battery voltage measurement and SoC LUT.
 */

#ifndef PLANTER_BSP_BATTERY_ADC_HPP_
#define PLANTER_BSP_BATTERY_ADC_HPP_

#include <cstdint>
#include "main.h"
#include "mutex.hpp"
#include "ports/i_battery_adc.hpp"

namespace bsp {

/**
 * @brief Measures battery voltage via VREFINT + ADC_CHANNEL_2 and converts to SoC percent.
 */
class BatteryAdc final : public domain::ports::IBatteryAdc {
public:
    BatteryAdc(ADC_HandleTypeDef* hadc, rtos::Mutex& adc_mutex);

    /**
     * @brief Measure battery voltage in centivolts (e.g. 397 = 3.97 V).
     * @return Battery voltage in 0.01 V units, or 0 on ADC error.
     */
    uint16_t readVoltageCentiV() override;

    /**
     * @brief Convert Li-Po voltage (0.01 V units) to state-of-charge percentage (0..100).
     */
    uint8_t voltageToPercent(uint16_t voltage_centi_v) const override {
        return convertVoltageToPercent(voltage_centi_v);
    }

    /**
     * @brief Static LUT conversion from Li-Po voltage (0.01 V units) to SoC percentage (0..100).
     */
    static uint8_t convertVoltageToPercent(uint16_t voltage_centi_v);

private:
    uint16_t sampleChannelAverage(uint32_t channel, uint8_t samples);

    ADC_HandleTypeDef* hadc_;
    rtos::Mutex& adc_mutex_;
};

} // namespace bsp

#endif /* PLANTER_BSP_BATTERY_ADC_HPP_ */
