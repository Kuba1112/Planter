/**
 * @file pump_actuator.cpp
 * @brief Implementation of @ref bsp::PumpActuator.
 */

#include "pump_actuator.hpp"
#include "cmsis_os.h"

namespace bsp {

namespace {
constexpr uint16_t kPwmMaxDuty = 999u;
constexpr uint16_t kPwmRampStep = 10u;
constexpr uint32_t kPwmRampDelayMs = 15u;
} // namespace

PumpActuator::PumpActuator(TIM_HandleTypeDef* htim, uint32_t channel)
    : htim_(htim), channel_(channel) {}

void PumpActuator::softStart() {
    if (htim_ == nullptr) {
        return;
    }

    (void)HAL_TIM_PWM_Start(htim_, channel_);
    for (uint16_t power = 0u; power <= kPwmMaxDuty; power = static_cast<uint16_t>(power + kPwmRampStep)) {
        __HAL_TIM_SET_COMPARE(htim_, channel_, power);
        osDelay(kPwmRampDelayMs);
    }
    __HAL_TIM_SET_COMPARE(htim_, channel_, kPwmMaxDuty);
}

void PumpActuator::stop() {
    if (htim_ == nullptr) {
        return;
    }
    __HAL_TIM_SET_COMPARE(htim_, channel_, 0u);
    (void)HAL_TIM_PWM_Stop(htim_, channel_);
}

} // namespace bsp
