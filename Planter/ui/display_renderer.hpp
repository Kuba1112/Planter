/**
 * @file display_renderer.hpp
 * @brief High-level text and bitmap renderer operating exclusively on @ref display Virtual API.
 */

#ifndef PLANTER_UI_DISPLAY_RENDERER_HPP_
#define PLANTER_UI_DISPLAY_RENDERER_HPP_

#include <cstddef>
#include <cstdint>
#include "display.h"

namespace ui {

/**
 * @brief Renders fonts, bitmaps, and PlantCare screens through the hardware-agnostic @ref display API.
 */
class DisplayRenderer {
public:
    static constexpr size_t kMaxStringLen = 24u;

    explicit DisplayRenderer(struct display* disp);

    /** @brief Clear the display memory. */
    void clear();

    /** @brief Put the display controller into sleep mode. */
    void sleep();

    /** @brief Wake the display controller from sleep mode. */
    void wakeup();

    /** @brief Position cursor at @p page (0..7) and @p col (0..131). */
    void setCursor(uint8_t page, uint8_t col);

    /** @brief Render a single printable ASCII character using Font5x8 + 1px spacing. */
    void printChar(char c);

    /** @brief Render a null-terminated string (bounded to @ref kMaxStringLen characters). */
    void printString(const char* str);

    /** @brief Draw the static Home screen layout (sunflower bitmap + labels). */
    void drawHomeFrame();

    /** @brief Print formatted temperature (e.g. "  23.45C") at (@p page, @p col). */
    void printTemp(int32_t temp_c_x100, uint8_t page, uint8_t col);

    /** @brief Print formatted air humidity (e.g. "   55%") at (@p page, @p col). */
    void printAirHum(uint8_t hum_pct, uint8_t page, uint8_t col);

    /** @brief Print formatted soil moisture (e.g. "   42% ") at (@p page, @p col). */
    void printSoilHum(uint8_t hum_pct, uint8_t page, uint8_t col);

    /** @brief Draw the Watering screen (pump icon + label). */
    void drawWateringScreen();

    /** @brief Draw the Soaking screen (water drop icon + label). */
    void drawSoakingScreen();

    /** @brief Draw the Details screen (battery voltage/SoC and hours since last watering). */
    void drawDetailsScreen(uint8_t volts, uint8_t cents, uint8_t batt_pct, uint32_t hours_ago);

private:
    void drawBitmap64x64(uint8_t start_col, const uint8_t* bitmap);

    struct display* disp_;
};

} // namespace ui

#endif /* PLANTER_UI_DISPLAY_RENDERER_HPP_ */
