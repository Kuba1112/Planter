/**
 * @file stm32_watchdog.hpp
 * @brief Register-level STM32F103 Independent Watchdog (IWDG) implementation.
 *
 * Configured with prescaler /256 and reload 4095 (1,048,576 LSI ticks):
 *  - ~26.2 s at nominal 40 kHz LSI (~17.5 s at worst-case 60 kHz LSI).
 *  - Shares LSI with RTC (15 s STOP = 600,000 LSI ticks), guaranteeing a constant
 *    +74% margin across all LSI silicon/temperature variations.
 */

#ifndef PLANTER_BSP_STM32_WATCHDOG_HPP_
#define PLANTER_BSP_STM32_WATCHDOG_HPP_

#include "ports/i_watchdog.hpp"

namespace bsp {

/** @brief STM32F103 hardware Independent Watchdog (IWDG). */
class Stm32Watchdog final : public domain::ports::IWatchdog {
public:
    /** @brief Configure and start IWDG (cannot be stopped once started until reset). */
    void start();

    /** @brief Reload the IWDG down-counter (0xAAAA). */
    void kick() override;
};

} // namespace bsp

#endif /* PLANTER_BSP_STM32_WATCHDOG_HPP_ */
