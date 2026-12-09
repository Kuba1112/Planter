/**
 * @file display_renderer.cpp
 * @brief Implementation of @ref ui::DisplayRenderer.
 */

#include "display_renderer.hpp"
#include <cstdio>
#include "graphics.h"

namespace ui {

DisplayRenderer::DisplayRenderer(struct display* disp) : disp_(disp) {}

void DisplayRenderer::clear() {
    (void)display_clear(disp_);
}

void DisplayRenderer::sleep() {
    (void)display_sleep(disp_);
}

void DisplayRenderer::wakeup() {
    (void)display_wakeup(disp_);
}

void DisplayRenderer::setCursor(uint8_t page, uint8_t col) {
    (void)display_set_cursor(disp_, page, col);
}

void DisplayRenderer::printChar(char c) {
    if ((c < 32) || (c > 127)) {
        return;
    }
    const uint8_t idx = static_cast<uint8_t>(c - 32);
    uint8_t glyph[6] = {
        Font5x8[idx][0], Font5x8[idx][1], Font5x8[idx][2],
        Font5x8[idx][3], Font5x8[idx][4], 0x00u
    };
    (void)display_write_data(disp_, glyph, sizeof(glyph));
}

void DisplayRenderer::printString(const char* str) {
    if (str == nullptr) {
        return;
    }
    for (size_t i = 0u; (i < kMaxStringLen) && (str[i] != '\0'); ++i) {
        printChar(str[i]);
    }
}

void DisplayRenderer::drawBitmap64x64(uint8_t start_col, const uint8_t* bitmap) {
    if (bitmap == nullptr) {
        return;
    }
    for (uint8_t page = 0u; page < 8u; ++page) {
        setCursor(page, start_col);
        (void)display_write_data(disp_, &bitmap[static_cast<size_t>(page) * 64u], 64u);
    }
}

void DisplayRenderer::drawHomeFrame() {
    drawBitmap64x64(64u, Sunflower_Bitmap);
    setCursor(0u, 2u); printString("==========");
    setCursor(1u, 2u); printString(" Temp&Hum");
    setCursor(4u, 2u); printString("==========");
    setCursor(5u, 2u); printString(" Soil Hum");
    setCursor(7u, 2u); printString("==========");
}

void DisplayRenderer::printTemp(int32_t temp_c_x100, uint8_t page, uint8_t col) {
    char buf[20];
    const int32_t int_part = temp_c_x100 / 100;
    int32_t frac_part = temp_c_x100 % 100;
    if (frac_part < 0) {
        frac_part = -frac_part;
    }
    (void)std::snprintf(buf, sizeof(buf), "  %ld.%02ldC",
                        static_cast<long>(int_part), static_cast<long>(frac_part));
    setCursor(page, col);
    printString(buf);
}

void DisplayRenderer::printAirHum(uint8_t hum_pct, uint8_t page, uint8_t col) {
    char buf[12];
    (void)std::snprintf(buf, sizeof(buf), "   %-3u%%", static_cast<unsigned>(hum_pct));
    setCursor(page, col);
    printString(buf);
}

void DisplayRenderer::printSoilHum(uint8_t hum_pct, uint8_t page, uint8_t col) {
    char buf[12];
    (void)std::snprintf(buf, sizeof(buf), "   %-3u%%", static_cast<unsigned>(hum_pct));
    setCursor(page, col);
    printString(buf);
}

void DisplayRenderer::drawWateringScreen() {
    clear();
    drawBitmap64x64(64u, WaterPump_Bitmap);
    setCursor(1u, 2u); printString("Watering!");
    setCursor(3u, 2u); printString("Time left:");
}

void DisplayRenderer::drawSoakingScreen() {
    clear();
    drawBitmap64x64(64u, WaterDrop_Bitmap);
    setCursor(2u, 2u); printString("Current soil");
    setCursor(3u, 2u); printString("moisture");
    setCursor(4u, 2u); printString("level:");
}

void DisplayRenderer::drawDetailsScreen(uint8_t volts, uint8_t cents, uint8_t batt_pct, uint32_t hours_ago) {
    clear();
    drawBitmap64x64(64u, Battery_Bitmap);
    setCursor(1u, 2u); printString("Last");
    setCursor(2u, 2u); printString("watered:");

    char buf[20];
    (void)std::snprintf(buf, sizeof(buf), "%luh ago", static_cast<unsigned long>(hours_ago));
    setCursor(3u, 2u);
    printString(buf);

    (void)std::snprintf(buf, sizeof(buf), "Bat:%u.%02uV %u%%",
                        static_cast<unsigned>(volts),
                        static_cast<unsigned>(cents),
                        static_cast<unsigned>(batt_pct));
    setCursor(5u, 2u);
    printString(buf);
}

} // namespace ui
