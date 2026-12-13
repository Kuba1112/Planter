/**
 * @file buttons.hpp
 * @brief Active-low hardware button reader with bounded debouncing for UI menus.
 */

#ifndef PLANTER_BSP_BUTTONS_HPP_
#define PLANTER_BSP_BUTTONS_HPP_

#include <cstdint>
#include "main.h"
#include "ports/i_buttons.hpp"

namespace bsp {

/** @brief Physical user buttons on the PlantCare board. */
using ButtonId = domain::ports::ButtonId;

/**
 * @brief Reads and debounces active-low GPIO buttons with bounded wait loops.
 */
class Buttons {
public:
    /** @return true if @p btn is currently held low. */
    static bool isPressed(ButtonId btn);

    /**
     * @brief Detect a debounced click (press + release, bounded to 3 s max hold).
     * @param btn Button to sample.
     * @return true if a complete click was detected.
     */
    static bool consumeClick(ButtonId btn);

    /**
     * @brief Measure hold duration of @p btn up to @p max_ms milliseconds.
     * @param btn    Button to measure.
     * @param max_ms Upper bound on wait time (Power of Ten Rule 2).
     * @return Hold duration in ms (0 if not pressed).
     */
    static uint32_t measureHoldMs(ButtonId btn, uint32_t max_ms);

    /**
     * @brief Wait until @p btn is released, bounded to @p max_ms milliseconds.
     */
    static void waitRelease(ButtonId btn, uint32_t max_ms = 3000u);

private:
    static GPIO_TypeDef* portOf(ButtonId btn);
    static uint16_t pinOf(ButtonId btn);
};

/** @brief Adapter exposing @ref Buttons via @ref domain::ports::IButtons. */
class Stm32Buttons final : public domain::ports::IButtons {
public:
    bool isPressed(ButtonId btn) const override { return Buttons::isPressed(btn); }
    bool consumeClick(ButtonId btn) override { return Buttons::consumeClick(btn); }
    uint32_t measureHoldMs(ButtonId btn, uint32_t max_ms) override {
        return Buttons::measureHoldMs(btn, max_ms);
    }
    void waitRelease(ButtonId btn, uint32_t max_ms = 3000u) override {
        Buttons::waitRelease(btn, max_ms);
    }
};

} // namespace bsp

#endif /* PLANTER_BSP_BUTTONS_HPP_ */
