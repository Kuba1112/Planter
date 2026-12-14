/**
 * @file display_renderer.hpp
 * @brief Framebuffer-backed OLED renderer with 1-px primitives, bold numeric font, and UI widgets.
 */

#ifndef PLANTER_UI_DISPLAY_RENDERER_HPP_
#define PLANTER_UI_DISPLAY_RENDERER_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include "assets.hpp"
#include "display.h"

namespace ui {

/** @brief Pixel drawing operation on the monochrome framebuffer. */
enum class PixelMode : uint8_t {
    Set = 0,  /**< Turn pixel ON (white). */
    Clear,    /**< Turn pixel OFF (black). */
    Invert    /**< Toggle pixel state. */
};

/** @brief Horizontal text alignment mode. */
enum class Align : uint8_t {
    Left = 0,
    Center,
    Right
};

/** @brief Service/RMA diagnostics snapshot rendered on the Diagnostics screen. */
struct DiagnosticsInfo {
    const char* fw_version{"unknown"};
    const char* last_reset{"OK"};
    uint32_t    reset_count{0u};
    uint32_t    last_fault_pc{0u};
    uint32_t    i2c_recoveries{0u};
    uint32_t    i2c_errors{0u};
};

/**
 * @brief Renders primitives, fonts, icons, and PlantCare screens into a 128x64 RAM framebuffer
 *        and flushes only modified pages over the hardware-agnostic @ref display Virtual API.
 */
class DisplayRenderer {
public:
    static constexpr uint8_t kWidth          = 128u;
    static constexpr uint8_t kHeight         = 64u;
    static constexpr uint8_t kPages          = 8u;
    static constexpr uint8_t kSh1106ColOffset = 2u;
    static constexpr size_t  kMaxStringLen   = 24u;

    explicit DisplayRenderer(struct display* disp);

    /* ---------- Framebuffer & hardware control ---------- */

    /** @brief Clear the entire RAM framebuffer (marks all pages dirty). */
    void clearBuffer();

    /** @brief Send only modified (dirty) pages to the OLED controller in 128-byte bursts. */
    void flush();

    /** @brief Force all pages to be marked dirty (e.g. after display wakeup). */
    void invalidateAll() { dirty_pages_ = 0xFFu; }

    /** @brief Put the display controller into low-power sleep mode. */
    void sleep();

    /** @brief Wake the display controller and force a full redraw on next flush. */
    void wakeup();

    /** @return Const reference to the 128x64 framebuffer (for unit tests / inspection). */
    const std::array<uint8_t, kPages * kWidth>& framebuffer() const { return fb_; }

    /** @return Current 8-bit dirty page mask. */
    uint8_t dirtyPages() const { return dirty_pages_; }

    /* ---------- 1-px graphics primitives ---------- */

    /** @brief Modify a single pixel at (@p x, @p y), clipped safely to [0..127] x [0..63]. */
    void setPixel(int16_t x, int16_t y, PixelMode mode = PixelMode::Set);

    /** @brief Draw a horizontal line starting at (@p x, @p y) of width @p w. */
    void drawHLine(int16_t x, int16_t y, uint8_t w, PixelMode mode = PixelMode::Set);

    /** @brief Draw a vertical line starting at (@p x, @p y) of height @p h. */
    void drawVLine(int16_t x, int16_t y, uint8_t h, PixelMode mode = PixelMode::Set);

    /** @brief Draw a 1-px rectangle outline. */
    void drawRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode = PixelMode::Set);

    /** @brief Fill a solid rectangle. */
    void fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode = PixelMode::Set);

    /** @brief Draw a rectangle with 1-px chamfered/rounded corners. */
    void drawRoundedRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode = PixelMode::Set);

    /** @brief Draw a filled rectangle with 1-px rounded corners. */
    void fillRoundedRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode = PixelMode::Set);

    /** @brief Draw a 12x12 monochrome icon at (@p x, @p y). */
    void drawIcon12(int16_t x, int16_t y, const assets::Icon12& icon, PixelMode mode = PixelMode::Set);

    /* ---------- Typography ---------- */

    /** @brief Draw a string in 5x8 ASCII font (6 px advance per char). */
    void drawText5x8(int16_t x, int16_t y, const char* str, PixelMode mode = PixelMode::Set);

    /** @brief Draw a 5x8 string aligned horizontally within [@p x, @p x + @p w). */
    void drawText5x8Aligned(int16_t x, int16_t y, uint8_t w, const char* str,
                            Align align, PixelMode mode = PixelMode::Set);

    /** @brief Measure pixel width of a 5x8 string. */
    static uint16_t measureText5x8(const char* str);

    /** @brief Draw a string using the bold 8x14 numeric font. */
    void drawBigText(int16_t x, int16_t y, const char* str, PixelMode mode = PixelMode::Set);

    /** @brief Measure pixel width of a bold 8x14 numeric string. */
    static uint16_t measureBigText(const char* str);

    /* ---------- Reusable UI widgets ---------- */

    /** @brief Draw top header bar with centered title and separator line at y=11. */
    void drawHeader(const char* title);

    /** @brief Draw Home top status bar: plant name on left, battery % and icon on right. */
    void drawStatusBar(const char* plant_name, uint8_t battery_pct);

    /** @brief Draw a 18x8 battery icon with dynamic fill level (0..100%). */
    void drawBatteryIcon(int16_t x, int16_t y, uint8_t pct);

    /** @brief Draw a rounded progress bar with optional vertical threshold marker (0..100, >100 = none). */
    void drawProgressBar(int16_t x, int16_t y, uint8_t w, uint8_t h,
                         uint8_t pct, uint8_t marker_pct = 255u);

    /** @brief Draw a full-width Settings menu row with inverted highlight when selected. */
    void drawMenuItem(int16_t y, const char* label, const char* value,
                      bool selected, bool editing);

    /* ---------- High-level PlantCare screens ---------- */

    /** @brief Render the complete Home screen (status bar, temp/hum tiles, soil bar). */
    void renderHomeScreen(const char* plant_name,
                          uint8_t battery_pct,
                          int32_t temp_c_x100,
                          uint8_t air_hum_pct,
                          uint8_t soil_hum_pct,
                          uint8_t watering_point_pct);

    /** @brief Render the Watering screen. */
    void renderWateringScreen(uint8_t soil_hum_pct);

    /** @brief Render the Soaking screen with live soil moisture bar. */
    void renderSoakingScreen(uint8_t soil_hum_pct, uint8_t target_pct);

    /** @brief Render the Details screen (last watered hours + battery voltage & SoC). */
    void renderDetailsScreen(uint8_t volts, uint8_t cents, uint8_t batt_pct, uint32_t hours_ago);

    /** @brief Render the 24H Analysis screen (ready or waiting state). */
    void renderDataScreen(bool ready,
                          const char* light_status,
                          const char* temp_status,
                          const char* hum_status);

    /** @brief Render the live Light Sensor intensity screen. */
    void renderLightLuxScreen(uint32_t lux);

    /** @brief Render the Settings menu screen. */
    void renderSettingsScreen(uint8_t selected,
                              bool edit_mode,
                              bool calib_trigger,
                              uint8_t watering_point_pct,
                              const char* plant_name);

    /** @brief Render the calibration confirmation prompt. */
    void renderCalibrationPrompt();

    /** @brief Render a live DRY/WET calibration measurement step. */
    void renderCalibrationStep(const char* step_title, uint16_t raw_adc);

    /** @brief Render a centered status message screen (e.g. Calibration complete/cancelled). */
    void renderMessageScreen(const char* title, const char* line1, const char* line2);

    /** @brief Render a 3-line safety alert screen (e.g. Low Battery / No Water / Sensor Error). */
    void renderWateringFaultScreen(const char* title,
                                   const char* line1,
                                   const char* line2,
                                   const char* line3 = nullptr);

    /** @brief Render the service/RMA diagnostics screen (FW version, resets, fault PC, I2C health). */
    void renderDiagnosticsScreen(const DiagnosticsInfo& info);

private:
    static const assets::BigGlyph* findBigGlyph(char ch);

    struct display* disp_;
    std::array<uint8_t, kPages * kWidth> fb_{};
    uint8_t dirty_pages_{0xFFu};
};

} // namespace ui

#endif /* PLANTER_UI_DISPLAY_RENDERER_HPP_ */
