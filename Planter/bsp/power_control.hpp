/**
 * @file power_control.hpp
 * @brief STM32F103 power rails, RTC counter/alarm, and STOP mode control.
 */

#ifndef PLANTER_BSP_POWER_CONTROL_HPP_
#define PLANTER_BSP_POWER_CONTROL_HPP_

#include <cstdint>
#include "main.h"
#include "ports/i_power_control.hpp"

namespace bsp {

/**
 * @brief Controls sensor power rail, RTC timekeeping, and STM32 STOP sleep mode.
 */
class PowerControl final : public domain::ports::IPowerControl {
public:
    /**
     * @brief Construct power controller bound to MCU RTC, ADC, and sensor power GPIO.
     */
    PowerControl(RTC_HandleTypeDef* hrtc,
                 ADC_HandleTypeDef* hadc,
                 GPIO_TypeDef* sensor_pwr_port,
                 uint16_t sensor_pwr_pin);

    /** @brief Configure unused PC/PD pins as analog and disable DBG in STOP mode. */
    void configureUnusedPins();

    /** @brief Enable sensor power rail, wait 100 ms for settling, and calibrate ADC. */
    void sensorsPowerUp() override;

    /** @brief Stop ADC conversions and disable sensor power rail. */
    void sensorsPowerDown() override;

    /** @return Synchronized 32-bit RTC counter value in seconds. */
    uint32_t rtcCounter() const override;

    /**
     * @brief Enter STM32 STOP mode with low-power regulator for @p seconds_to_sleep.
     * @param seconds_to_sleep Wakeup alarm offset in seconds.
     */
    void enterStopMode(uint32_t seconds_to_sleep);

    /**
     * @brief STM32F1 workaround for RTC Alarm ISR: waits for RTOFF and clears ALRF/EXTI17.
     */
    static void handleRtcAlarmIrq();

private:
    void setRtcAlarmSeconds(uint32_t seconds_to_sleep);

    RTC_HandleTypeDef* hrtc_;
    ADC_HandleTypeDef* hadc_;
    GPIO_TypeDef* sensor_pwr_port_;
    uint16_t sensor_pwr_pin_;
};

} // namespace bsp

#endif /* PLANTER_BSP_POWER_CONTROL_HPP_ */
