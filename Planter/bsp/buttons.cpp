/**
 * @file buttons.cpp
 * @brief Implementation of @ref bsp::Buttons.
 */

#include "buttons.hpp"
#include "cmsis_os.h"

namespace bsp {

namespace {
constexpr uint32_t kDebounceMs = 50u;
constexpr uint32_t kMaxHoldWaitMs = 3000u;
} // namespace

GPIO_TypeDef* Buttons::portOf(ButtonId btn) {
    switch (btn) {
        case ButtonId::A: return BUTTON_A_GPIO_Port;
        case ButtonId::B: return BUTTON_B_GPIO_Port;
        case ButtonId::C: return BUTTON_C_GPIO_Port;
        default:          return BUTTON_A_GPIO_Port;
    }
}

uint16_t Buttons::pinOf(ButtonId btn) {
    switch (btn) {
        case ButtonId::A: return BUTTON_A_Pin;
        case ButtonId::B: return BUTTON_B_Pin;
        case ButtonId::C: return BUTTON_C_Pin;
        default:          return BUTTON_A_Pin;
    }
}

bool Buttons::isPressed(ButtonId btn) {
    return HAL_GPIO_ReadPin(portOf(btn), pinOf(btn)) == GPIO_PIN_RESET;
}

void Buttons::waitRelease(ButtonId btn, uint32_t max_ms) {
    const uint32_t start = HAL_GetTick();
    while (isPressed(btn) && ((HAL_GetTick() - start) < max_ms)) {
        osDelay(10u);
    }
}

bool Buttons::consumeClick(ButtonId btn) {
    if (!isPressed(btn)) {
        return false;
    }
    osDelay(kDebounceMs);
    if (!isPressed(btn)) {
        return false;
    }
    waitRelease(btn, kMaxHoldWaitMs);
    osDelay(kDebounceMs);
    return true;
}

uint32_t Buttons::measureHoldMs(ButtonId btn, uint32_t max_ms) {
    if (!isPressed(btn)) {
        return 0u;
    }
    const uint32_t start = HAL_GetTick();
    while (isPressed(btn) && ((HAL_GetTick() - start) < max_ms)) {
        osDelay(10u);
    }
    return HAL_GetTick() - start;
}

} // namespace bsp
