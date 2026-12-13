/**
 * @file stm32_watchdog.cpp
 * @brief Implementation of @ref bsp::Stm32Watchdog using CMSIS IWDG registers.
 */

#include "stm32_watchdog.hpp"
#include "main.h"

namespace bsp {

namespace {
constexpr uint32_t kIwdgKeyReload = 0x0000AAAAu;
constexpr uint32_t kIwdgKeyUnlock = 0x00005555u;
constexpr uint32_t kIwdgKeyStart  = 0x0000CCCCu;
constexpr uint32_t kIwdgPrDiv256  = 0x00000006u; /* PR[2:0] = 110 -> /256 */
constexpr uint32_t kIwdgMaxReload = 0x00000FFFu; /* 4095 -> 1,048,576 LSI ticks */
constexpr uint32_t kStatusMaxIter = 0x1FFFFu;
} // namespace

void Stm32Watchdog::start() {
#ifdef DEBUG
    /* Freeze IWDG when CPU is halted on a debugger breakpoint during development. */
    DBGMCU->CR |= DBGMCU_CR_DBG_IWDG_STOP;
#endif

    IWDG->KR = kIwdgKeyStart;
    IWDG->KR = kIwdgKeyUnlock;
    IWDG->PR = kIwdgPrDiv256;
    IWDG->RLR = kIwdgMaxReload;

    for (uint32_t i = 0u; i < kStatusMaxIter; ++i) {
        if (IWDG->SR == 0u) {
            break;
        }
    }

    IWDG->KR = kIwdgKeyReload;
}

void Stm32Watchdog::kick() {
    IWDG->KR = kIwdgKeyReload;
}

} // namespace bsp
