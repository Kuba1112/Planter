/**
 * @file stm32_clock.hpp
 * @brief STM32 HAL + CMSIS-RTOS v2 implementation of @ref domain::ports::ISystemClock.
 */

#ifndef PLANTER_BSP_STM32_CLOCK_HPP_
#define PLANTER_BSP_STM32_CLOCK_HPP_

#include "cmsis_os.h"
#include "main.h"
#include "ports/i_system_clock.hpp"

namespace bsp {

/** @brief Production system clock backed by HAL_GetTick() and osDelay(). */
class Stm32Clock final : public domain::ports::ISystemClock {
public:
    uint32_t nowMs() const override { return HAL_GetTick(); }
    void delayMs(uint32_t ms) override { osDelay(ms); }
};

} // namespace bsp

#endif /* PLANTER_BSP_STM32_CLOCK_HPP_ */
