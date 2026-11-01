#ifndef SRC_LCD_LIB_H_
#define SRC_LCD_LIB_H_

#include <stdint.h>
#include "sh1106.h"

// ---------------------------------------------- variables ---------------------------------------
extern sh1106_handle_t lcd_screen;

// ---------------------------------------------- functions ---------------------------------------
sh1106_status_t LCD_DrawBigCat(sh1106_handle_t *disp, uint8_t x_col);
sh1106_status_t LCD_LoadHomeScreen(sh1106_handle_t *disp);
sh1106_status_t LCD_PrintTemp(sh1106_handle_t *disp, int32_t tempC, uint8_t page, uint8_t col);
sh1106_status_t LCD_PrintHum(sh1106_handle_t *disp, uint8_t hum, uint8_t page, uint8_t col);
sh1106_status_t LCD_PrintAirHum(sh1106_handle_t *disp, uint8_t air_hum, uint8_t page, uint8_t col);
sh1106_status_t LCD_WateringScreen(sh1106_handle_t *disp);
sh1106_status_t LCD_SoakingScreen(sh1106_handle_t *disp);
sh1106_status_t LCD_PrintDetailsScreen(sh1106_handle_t *lcd, uint8_t volts, uint8_t cents, uint8_t batt_p, int16_t time);
sh1106_status_t LCD_PrintDataScreen(sh1106_handle_t *lcd, uint32_t vpd_pa, const char* status_msg);

#endif /* SRC_LCD_LIB_H_ */
