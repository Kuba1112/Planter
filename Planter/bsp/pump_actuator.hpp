/**
 * @file pump_actuator.hpp
 * @brief PWM water pump actuator with soft-start ramp.
 */

#ifndef PLANTER_BSP_PUMP_ACTUATOR_HPP_
#define PLANTER_BSP_PUMP_ACTUATOR_HPP_

#include <cstdint>
#include "main.h"
#include "ports/i_pump_actuator.hpp"

namespace bsp {

/**
 * @brief Controls the PWM-driven water pump with soft-start to prevent voltage brownouts.
 */
class PumpActuator final : public domain::ports::IPumpActuator {
public:
    PumpActuator(TIM_HandleTypeDef* htim, uint32_t channel);

    /**
     * @brief Ramp PWM duty cycle from 0 to 100% (999) in small steps.
     */
    void softStart() override;

    /**
     * @brief Immediately set PWM duty to 0 and stop the timer channel.
     */
    void stop() override;

private:
    TIM_HandleTypeDef* htim_;
    uint32_t channel_;
};

} // namespace bsp

#endif /* PLANTER_BSP_PUMP_ACTUATOR_HPP_ */
