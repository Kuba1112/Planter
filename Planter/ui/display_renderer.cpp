/**
 * @file display_renderer.cpp
 * @brief Implementation of framebuffer-backed @ref ui::DisplayRenderer.
 */

#include "display_renderer.hpp"
#include "format_utils.hpp"
#include <cstring>

namespace ui {

DisplayRenderer::DisplayRenderer(struct display* disp) : disp_(disp) {
    clearBuffer();
}

void DisplayRenderer::clearBuffer() {
    fb_.fill(0x00u);
    dirty_pages_ = 0xFFu;
}

void DisplayRenderer::flush() {
    if ((disp_ == nullptr) || (dirty_pages_ == 0u)) {
        return;
    }

    for (uint8_t page = 0u; page < kPages; ++page) {
        if ((dirty_pages_ & static_cast<uint8_t>(1u << page)) != 0u) {
            if (display_set_cursor(disp_, page, kSh1106ColOffset) == DRIVER_STATUS_OK) {
                (void)display_write_data(disp_, &fb_[static_cast<size_t>(page) * kWidth], kWidth);
            }
        }
    }
    dirty_pages_ = 0u;
}

void DisplayRenderer::sleep() {
    (void)display_sleep(disp_);
}

void DisplayRenderer::wakeup() {
    (void)display_wakeup(disp_);
    dirty_pages_ = 0xFFu;
}

void DisplayRenderer::setPixel(int16_t x, int16_t y, PixelMode mode) {
    if ((x < 0) || (x >= kWidth) || (y < 0) || (y >= kHeight)) {
        return;
    }

    const uint8_t page = static_cast<uint8_t>(y >> 3);
    const uint8_t bit = static_cast<uint8_t>(1u << (y & 7));
    uint8_t& cell = fb_[static_cast<size_t>(page) * kWidth + static_cast<size_t>(x)];
    const uint8_t prev = cell;

    if (mode == PixelMode::Set) {
        cell |= bit;
    } else if (mode == PixelMode::Clear) {
        cell &= static_cast<uint8_t>(~bit);
    } else {
        cell ^= bit;
    }

    if (cell != prev) {
        dirty_pages_ |= static_cast<uint8_t>(1u << page);
    }
}

void DisplayRenderer::drawHLine(int16_t x, int16_t y, uint8_t w, PixelMode mode) {
    for (uint8_t i = 0u; i < w; ++i) {
        setPixel(static_cast<int16_t>(x + i), y, mode);
    }
}

void DisplayRenderer::drawVLine(int16_t x, int16_t y, uint8_t h, PixelMode mode) {
    for (uint8_t i = 0u; i < h; ++i) {
        setPixel(x, static_cast<int16_t>(y + i), mode);
    }
}

void DisplayRenderer::drawRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode) {
    if ((w == 0u) || (h == 0u)) {
        return;
    }
    drawHLine(x, y, w, mode);
    drawHLine(x, static_cast<int16_t>(y + h - 1), w, mode);
    drawVLine(x, y, h, mode);
    drawVLine(static_cast<int16_t>(x + w - 1), y, h, mode);
}

void DisplayRenderer::fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode) {
    for (uint8_t row = 0u; row < h; ++row) {
        drawHLine(x, static_cast<int16_t>(y + row), w, mode);
    }
}

void DisplayRenderer::drawRoundedRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode) {
    if ((w < 3u) || (h < 3u)) {
        drawRect(x, y, w, h, mode);
        return;
    }
    drawHLine(static_cast<int16_t>(x + 1), y, static_cast<uint8_t>(w - 2u), mode);
    drawHLine(static_cast<int16_t>(x + 1), static_cast<int16_t>(y + h - 1), static_cast<uint8_t>(w - 2u), mode);
    drawVLine(x, static_cast<int16_t>(y + 1), static_cast<uint8_t>(h - 2u), mode);
    drawVLine(static_cast<int16_t>(x + w - 1), static_cast<int16_t>(y + 1), static_cast<uint8_t>(h - 2u), mode);
}

void DisplayRenderer::fillRoundedRect(int16_t x, int16_t y, uint8_t w, uint8_t h, PixelMode mode) {
    if ((w < 3u) || (h < 3u)) {
        fillRect(x, y, w, h, mode);
        return;
    }
    drawHLine(static_cast<int16_t>(x + 1), y, static_cast<uint8_t>(w - 2u), mode);
    fillRect(x, static_cast<int16_t>(y + 1), w, static_cast<uint8_t>(h - 2u), mode);
    drawHLine(static_cast<int16_t>(x + 1), static_cast<int16_t>(y + h - 1), static_cast<uint8_t>(w - 2u), mode);
}

void DisplayRenderer::drawIcon12(int16_t x, int16_t y, const assets::Icon12& icon, PixelMode mode) {
    for (uint8_t row = 0u; row < 12u; ++row) {
        const uint16_t bits = icon[row];
        for (uint8_t col = 0u; col < 12u; ++col) {
            if ((bits & static_cast<uint16_t>(0x8000u >> col)) != 0u) {
                setPixel(static_cast<int16_t>(x + col), static_cast<int16_t>(y + row), mode);
            }
        }
    }
}

uint16_t DisplayRenderer::measureText5x8(const char* str) {
    if (str == nullptr) {
        return 0u;
    }
    size_t len = 0u;
    while ((len < kMaxStringLen) && (str[len] != '\0')) {
        ++len;
    }
    return (len > 0u) ? static_cast<uint16_t>(len * 6u - 1u) : 0u;
}

void DisplayRenderer::drawText5x8(int16_t x, int16_t y, const char* str, PixelMode mode) {
    if (str == nullptr) {
        return;
    }
    int16_t cx = x;
    for (size_t i = 0u; (i < kMaxStringLen) && (str[i] != '\0'); ++i) {
        const uint8_t ch = static_cast<uint8_t>(str[i]);
        if ((ch >= 32u) && (ch <= 127u)) {
            const auto& glyph = assets::kFont5x8[static_cast<size_t>(ch - 32u)];
            for (uint8_t col = 0u; col < 5u; ++col) {
                const uint8_t col_bits = glyph[col];
                for (uint8_t row = 0u; row < 8u; ++row) {
                    if ((col_bits & static_cast<uint8_t>(1u << row)) != 0u) {
                        setPixel(static_cast<int16_t>(cx + col), static_cast<int16_t>(y + row), mode);
                    }
                }
            }
        }
        cx = static_cast<int16_t>(cx + 6);
    }
}

void DisplayRenderer::drawText5x8Aligned(int16_t x, int16_t y, uint8_t w, const char* str,
                                         Align align, PixelMode mode) {
    const uint16_t tw = measureText5x8(str);
    int16_t tx = x;
    if ((align == Align::Center) && (w > tw)) {
        tx = static_cast<int16_t>(x + (w - tw) / 2u);
    } else if ((align == Align::Right) && (w > tw)) {
        tx = static_cast<int16_t>(x + (w - tw));
    }
    drawText5x8(tx, y, str, mode);
}

const assets::BigGlyph* DisplayRenderer::findBigGlyph(char ch) {
    for (size_t i = 0u; i < assets::kFontBig.size(); ++i) {
        if (assets::kFontBig[i].ch == ch) {
            return &assets::kFontBig[i];
        }
    }
    return nullptr;
}

uint16_t DisplayRenderer::measureBigText(const char* str) {
    if (str == nullptr) {
        return 0u;
    }
    uint16_t total = 0u;
    for (size_t i = 0u; (i < kMaxStringLen) && (str[i] != '\0'); ++i) {
        const assets::BigGlyph* g = findBigGlyph(str[i]);
        if (g != nullptr) {
            if (total > 0u) {
                total = static_cast<uint16_t>(total + 1u);
            }
            total = static_cast<uint16_t>(total + g->width);
        }
    }
    return total;
}

void DisplayRenderer::drawBigText(int16_t x, int16_t y, const char* str, PixelMode mode) {
    if (str == nullptr) {
        return;
    }
    int16_t cx = x;
    for (size_t i = 0u; (i < kMaxStringLen) && (str[i] != '\0'); ++i) {
        const assets::BigGlyph* g = findBigGlyph(str[i]);
        if (g == nullptr) {
            continue;
        }
        for (uint8_t row = 0u; row < 14u; ++row) {
            const uint8_t bits = g->rows[row];
            for (uint8_t col = 0u; col < g->width; ++col) {
                if ((bits & static_cast<uint8_t>(0x80u >> col)) != 0u) {
                    setPixel(static_cast<int16_t>(cx + col), static_cast<int16_t>(y + row), mode);
                }
            }
        }
        cx = static_cast<int16_t>(cx + g->width + 1);
    }
}

void DisplayRenderer::drawHeader(const char* title) {
    drawText5x8Aligned(0, 1, kWidth, title, Align::Center);
    drawHLine(0, 10, kWidth);
}

void DisplayRenderer::drawBatteryIcon(int16_t x, int16_t y, uint8_t pct) {
    if (pct > 100u) {
        pct = 100u;
    }
    drawRect(x, y, 16u, 8u);
    fillRect(static_cast<int16_t>(x + 16), static_cast<int16_t>(y + 2), 2u, 4u);
    const uint8_t fill_w = static_cast<uint8_t>((static_cast<uint16_t>(pct) * 12u + 50u) / 100u);
    if (fill_w > 0u) {
        fillRect(static_cast<int16_t>(x + 2), static_cast<int16_t>(y + 2), fill_w, 4u);
    }
}

void DisplayRenderer::drawStatusBar(const char* plant_name, uint8_t battery_pct) {
    drawText5x8(1, 1, plant_name);

    char batt_buf[8];
    BufWriter(batt_buf, sizeof(batt_buf)).appendUInt(battery_pct).appendChar('%');
    drawText5x8Aligned(74, 1, 32u, batt_buf, Align::Right);
    drawBatteryIcon(109, 1, battery_pct);
    drawHLine(0, 10, kWidth);
}

void DisplayRenderer::drawProgressBar(int16_t x, int16_t y, uint8_t w, uint8_t h,
                                      uint8_t pct, uint8_t marker_pct) {
    if ((w < 4u) || (h < 4u)) {
        return;
    }
    if (pct > 100u) {
        pct = 100u;
    }
    drawRoundedRect(x, y, w, h);
    const uint8_t inner_w = static_cast<uint8_t>(w - 4u);
    const uint8_t fill_w = static_cast<uint8_t>((static_cast<uint16_t>(pct) * inner_w) / 100u);
    if (fill_w > 0u) {
        fillRect(static_cast<int16_t>(x + 2), static_cast<int16_t>(y + 2),
                 fill_w, static_cast<uint8_t>(h - 4u));
    }
    if (marker_pct <= 100u) {
        const int16_t mx = static_cast<int16_t>(x + 2 + ((static_cast<uint16_t>(marker_pct) * inner_w) / 100u));
        drawVLine(mx, static_cast<int16_t>(y + 1), static_cast<uint8_t>(h - 2u), PixelMode::Invert);
    }
}

void DisplayRenderer::drawMenuItem(int16_t y, const char* label, const char* value,
                                   bool selected, bool editing) {
    const PixelMode fg = selected ? PixelMode::Clear : PixelMode::Set;
    if (selected) {
        fillRoundedRect(0, y, kWidth, 13u, PixelMode::Set);
    }
    drawText5x8(4, static_cast<int16_t>(y + 3), label, fg);

    char val_buf[20];
    BufWriter val_w(val_buf, sizeof(val_buf));
    if (editing && (value != nullptr)) {
        val_w.appendChar('<').appendStr(value).appendChar('>');
    } else if (value != nullptr) {
        val_w.appendStr(value);
    }
    drawText5x8Aligned(56, static_cast<int16_t>(y + 3), 68u, val_buf, Align::Right, fg);
}

void DisplayRenderer::renderHomeScreen(const char* plant_name,
                                       uint8_t battery_pct,
                                       int32_t temp_c_x100,
                                       uint8_t air_hum_pct,
                                       uint8_t soil_hum_pct,
                                       uint8_t watering_point_pct) {
    clearBuffer();
    drawStatusBar(plant_name, battery_pct);

    /* Left tile: Temperature (x=0..69, y=13..37) */
    drawRoundedRect(0, 13, 70u, 25u);
    drawIcon12(3, 19, assets::kIconTemp);
    const uint32_t abs_temp_x100 = (temp_c_x100 < 0)
                                       ? (0u - static_cast<uint32_t>(temp_c_x100))
                                       : static_cast<uint32_t>(temp_c_x100);
    const uint32_t int_part = abs_temp_x100 / 100u;
    const uint32_t frac_digit = (abs_temp_x100 % 100u) / 10u;
    char temp_buf[16];
    BufWriter temp_w(temp_buf, sizeof(temp_buf));
    if (temp_c_x100 < 0) {
        temp_w.appendChar('-');
    }
    temp_w.appendUInt(int_part).appendChar('.').appendUInt(frac_digit);
    drawBigText(17, 18, temp_buf);
    drawText5x8(58, 17, "o");
    drawText5x8(62, 24, "C");

    /* Right tile: Air Humidity (x=73..127, y=13..37) */
    drawRoundedRect(73, 13, 55u, 25u);
    drawIcon12(76, 19, assets::kIconDrop);
    char hum_buf[8];
    BufWriter(hum_buf, sizeof(hum_buf)).appendUInt(air_hum_pct).appendChar('%');
    drawBigText(90, 18, hum_buf);

    /* Bottom card: Soil moisture + progress bar with threshold marker (y=41..63) */
    drawIcon12(1, 41, assets::kIconSoil);
    drawText5x8(16, 43, "Soil");
    char soil_buf[16];
    BufWriter(soil_buf, sizeof(soil_buf))
        .appendUInt(soil_hum_pct)
        .appendStr("% (min ")
        .appendUInt(watering_point_pct)
        .appendStr("%)");
    drawText5x8Aligned(44, 43, 83u, soil_buf, Align::Right);
    drawProgressBar(0, 54, kWidth, 9u, soil_hum_pct, watering_point_pct);
}

void DisplayRenderer::renderWateringScreen(uint8_t soil_hum_pct) {
    clearBuffer();
    drawHeader("Watering");
    drawIcon12(10, 20, assets::kIconPump);
    drawText5x8(28, 22, "Pump active...");
    char buf[16];
    BufWriter(buf, sizeof(buf)).appendStr("Soil: ").appendUInt(soil_hum_pct).appendChar('%');
    drawText5x8Aligned(0, 38, kWidth, buf, Align::Center);
    drawProgressBar(8, 50, 112u, 10u, soil_hum_pct, 90u);
}

void DisplayRenderer::renderSoakingScreen(uint8_t soil_hum_pct, uint8_t target_pct) {
    clearBuffer();
    drawHeader("Soaking");
    drawIcon12(10, 18, assets::kIconDrop);
    char big_buf[8];
    BufWriter(big_buf, sizeof(big_buf)).appendUInt(soil_hum_pct).appendChar('%');
    drawBigText(30, 17, big_buf);

    char tgt_buf[16];
    BufWriter(tgt_buf, sizeof(tgt_buf)).appendStr("Goal ").appendUInt(target_pct).appendChar('%');
    drawText5x8Aligned(72, 21, 52u, tgt_buf, Align::Right);
    drawProgressBar(4, 42, 120u, 12u, soil_hum_pct, target_pct);
    drawText5x8Aligned(0, 56, kWidth, "Stabilizing...", Align::Center);
}

void DisplayRenderer::renderDetailsScreen(uint8_t volts, uint8_t cents, uint8_t batt_pct, uint32_t hours_ago) {
    clearBuffer();
    drawHeader("Details");

    /* Card 1: Last watered */
    drawRoundedRect(0, 14, kWidth, 21u);
    drawIcon12(4, 18, assets::kIconClock);
    drawText5x8(20, 21, "Watered:");
    char time_buf[16];
    BufWriter(time_buf, sizeof(time_buf)).appendUInt(hours_ago).appendStr("h ago");
    drawText5x8Aligned(72, 21, 52u, time_buf, Align::Right);

    /* Card 2: Battery */
    drawRoundedRect(0, 38, kWidth, 25u);
    drawBatteryIcon(5, 42, batt_pct);
    char bat_buf[20];
    BufWriter(bat_buf, sizeof(bat_buf))
        .appendUInt(volts)
        .appendChar('.')
        .appendUInt(cents, 2u, '0')
        .appendStr("V  ")
        .appendUInt(batt_pct)
        .appendChar('%');
    drawText5x8Aligned(28, 42, 95u, bat_buf, Align::Right);
    drawProgressBar(5, 53, 118u, 7u, batt_pct);
}

void DisplayRenderer::renderDataScreen(bool ready,
                                       const char* light_status,
                                       const char* temp_status,
                                       const char* hum_status) {
    clearBuffer();
    drawHeader("24H Analysis");

    if (!ready) {
        drawRoundedRect(4, 18, 120u, 38u);
        drawText5x8Aligned(0, 26, kWidth, "Wait for first", Align::Center);
        drawText5x8Aligned(0, 38, kWidth, "24h cycle...", Align::Center);
        return;
    }

    drawIcon12(2, 14, assets::kIconSun);
    drawText5x8(18, 16, "Light");
    drawText5x8Aligned(54, 16, 72u, light_status, Align::Right);

    drawIcon12(2, 30, assets::kIconTemp);
    drawText5x8(18, 32, "Temp");
    drawText5x8Aligned(54, 32, 72u, temp_status, Align::Right);

    drawIcon12(2, 46, assets::kIconDrop);
    drawText5x8(18, 48, "Hum");
    drawText5x8Aligned(54, 48, 72u, hum_status, Align::Right);
}

void DisplayRenderer::renderLightLuxScreen(uint32_t lux) {
    clearBuffer();
    drawHeader("Light Sensor");
    drawIcon12(6, 22, assets::kIconSun);

    char lux_buf[16];
    BufWriter(lux_buf, sizeof(lux_buf)).appendUInt(lux);
    const uint16_t bw = measureBigText(lux_buf);
    const int16_t bx = (bw < 84u) ? static_cast<int16_t>(22 + (84u - bw) / 2u) : 22;
    drawBigText(bx, 21, lux_buf);
    drawText5x8(110, 27, "lx");

    const uint8_t bar_pct = (lux >= 20000u) ? 100u : static_cast<uint8_t>((lux * 100u) / 20000u);
    drawProgressBar(4, 45, 120u, 9u, bar_pct);
    drawText5x8Aligned(0, 56, kWidth, "Press any key", Align::Center);
}

void DisplayRenderer::renderSettingsScreen(uint8_t selected,
                                           bool edit_mode,
                                           bool calib_trigger,
                                           uint8_t watering_point_pct,
                                           const char* plant_name) {
    clearBuffer();
    drawHeader("Settings");

    drawMenuItem(14, "Calibrate", calib_trigger ? "YES" : "NO", selected == 0u, edit_mode && (selected == 0u));

    char pt_buf[8];
    BufWriter(pt_buf, sizeof(pt_buf)).appendUInt(watering_point_pct).appendChar('%');
    drawMenuItem(30, "Water at", pt_buf, selected == 1u, edit_mode && (selected == 1u));

    drawMenuItem(46, "Plant", plant_name, selected == 2u, edit_mode && (selected == 2u));
}

void DisplayRenderer::renderCalibrationPrompt() {
    clearBuffer();
    drawHeader("Calibration");
    drawRoundedRect(2, 16, 124u, 28u);
    drawText5x8Aligned(0, 22, kWidth, "Begin soil sensor", Align::Center);
    drawText5x8Aligned(0, 32, kWidth, "calibration?", Align::Center);
    drawText5x8Aligned(0, 52, kWidth, "UP: YES   DOWN: NO", Align::Center);
}

void DisplayRenderer::renderCalibrationStep(const char* step_title, uint16_t raw_adc) {
    clearBuffer();
    drawHeader(step_title);

    char raw_buf[12];
    BufWriter(raw_buf, sizeof(raw_buf)).appendUInt(raw_adc);
    const uint16_t bw = measureBigText(raw_buf);
    const int16_t bx = (bw < kWidth) ? static_cast<int16_t>((kWidth - bw) / 2u) : 0;
    drawBigText(bx, 22, raw_buf);

    const uint8_t bar_pct = static_cast<uint8_t>((static_cast<uint32_t>(raw_adc) * 100u) / 4095u);
    drawProgressBar(8, 41, 112u, 8u, bar_pct);
    drawText5x8Aligned(0, 54, kWidth, "Save -> O button", Align::Center);
}

void DisplayRenderer::renderMessageScreen(const char* title, const char* line1, const char* line2) {
    clearBuffer();
    drawHeader(title);
    drawRoundedRect(4, 18, 120u, 36u);
    drawText5x8Aligned(0, 26, kWidth, line1, Align::Center);
    drawText5x8Aligned(0, 39, kWidth, line2, Align::Center);
}

void DisplayRenderer::renderWateringFaultScreen(const char* title,
                                                const char* line1,
                                                const char* line2,
                                                const char* line3) {
    clearBuffer();
    drawHeader(title);
    drawRoundedRect(2, 15, 124u, 46u);
    drawText5x8Aligned(0, 21, kWidth, line1, Align::Center);
    drawText5x8Aligned(0, 34, kWidth, line2, Align::Center);
    if ((line3 != nullptr) && (line3[0] != '\0')) {
        drawText5x8Aligned(0, 47, kWidth, line3, Align::Center);
    }
}

void DisplayRenderer::renderDiagnosticsScreen(const DiagnosticsInfo& info) {
    clearBuffer();
    drawHeader("Diagnostics");

    char line[24];
    BufWriter(line, sizeof(line))
        .appendStr("FW ")
        .appendStr((info.fw_version != nullptr) ? info.fw_version : "unknown");
    drawText5x8(2, 13, line);

    BufWriter(line, sizeof(line))
        .appendStr("Rst:")
        .appendUInt(info.reset_count)
        .appendStr(" (")
        .appendStr((info.last_reset != nullptr) ? info.last_reset : "OK")
        .appendChar(')');
    drawText5x8(2, 23, line);

    if (info.last_fault_pc != 0u) {
        BufWriter(line, sizeof(line))
            .appendStr("PC: ")
            .appendHex32(info.last_fault_pc, true);
    } else {
        BufWriter(line, sizeof(line)).appendStr("Fault: NONE");
    }
    drawText5x8(2, 33, line);

    BufWriter(line, sizeof(line))
        .appendStr("I2C r:")
        .appendUInt(info.i2c_recoveries)
        .appendStr(" e:")
        .appendUInt(info.i2c_errors);
    drawText5x8(2, 43, line);

    drawText5x8Aligned(0, 55, kWidth, "Press any key", Align::Center);
}

} // namespace ui
