#include "Lcd.h"
#include "sh1106.h"
#include "Lcd_graphics.h"
#include <stdio.h>

sh1106_status_t LCD_DrawBigCat(sh1106_handle_t *disp, uint8_t x_col) {
    uint16_t data_index = 0;
    for (uint8_t page = 0; page < 8; page++) {
        SH1106_SetCursor(disp, page, x_col);
        for (uint8_t col = 0; col < 128; col++) {
            SH1106_SendData(disp, BigCat_Bitmap[data_index]);
            data_index++;
        }
    }
    SH1106_SetCursor(disp, 1, 2);
    SH1106_PrintString(disp, "Temp&Hum");
    SH1106_SetCursor(disp, 5, 2);
    SH1106_PrintString(disp, "Soil Hum");
    return SH1106_OK;
}

sh1106_status_t LCD_LoadHomeScreen(sh1106_handle_t *disp){
	uint16_t data_index = 0;
	for (uint8_t page = 0; page < 8; page++) {
		SH1106_SetCursor(disp, page, 64);
		for (uint8_t col = 0; col < 64; col++) {
			SH1106_SendData(disp, Sunflower_Bitmap[data_index]);
			data_index++;
		}
	}
    SH1106_SetCursor(disp, 0, 2);
    SH1106_PrintString(disp, "==========");
    SH1106_SetCursor(disp, 1, 2);
    SH1106_PrintString(disp, " Temp&Hum");
    SH1106_SetCursor(disp, 4, 2);
    SH1106_PrintString(disp, "==========");
    SH1106_SetCursor(disp, 5, 2);
    SH1106_PrintString(disp, " Soil Hum");
    SH1106_SetCursor(disp, 7, 2);
    SH1106_PrintString(disp, "==========");
	return SH1106_OK;
}

sh1106_status_t LCD_PrintTemp(sh1106_handle_t *disp, int32_t tempC, uint8_t page, uint8_t col){
	char lcd_buffer[32];
	int32_t temp = tempC;
	int32_t int_part = temp/100;
	int32_t frac_part = temp%100;
	if(frac_part < 0) frac_part = -frac_part;
	snprintf(lcd_buffer, sizeof(lcd_buffer), "  %ld.%02ldC", int_part, frac_part);
	SH1106_SetCursor(disp, page, col);
	SH1106_PrintString(disp, lcd_buffer);
	return SH1106_OK;
}

sh1106_status_t LCD_PrintHum(sh1106_handle_t *disp, uint8_t hum, uint8_t page, uint8_t col){
	char lcd_buffer[16];
	snprintf(lcd_buffer, sizeof(lcd_buffer), "   %-3d%%", hum);
	SH1106_SetCursor(disp, page, col);
	SH1106_PrintString(disp, lcd_buffer);
	return SH1106_OK;
}

sh1106_status_t LCD_PrintAirHum(sh1106_handle_t *disp, uint8_t air_hum, uint8_t page, uint8_t col){
	char lcd_buffer[8];
	snprintf(lcd_buffer, sizeof(lcd_buffer), "   %d%%", air_hum);
	SH1106_SetCursor(disp, page, col);
	SH1106_PrintString(disp, lcd_buffer);
	return SH1106_OK;
}

sh1106_status_t LCD_WateringScreen(sh1106_handle_t *disp){
	SH1106_Clear(disp);
	uint16_t data_index = 0;
	for (uint8_t page = 0; page < 8; page++) {
		SH1106_SetCursor(disp, page, 64);
		for (uint8_t col = 0; col < 64; col++) {
			SH1106_SendData(disp, WaterPump_Bitmap[data_index]);
			data_index++;
		}
	}
    SH1106_SetCursor(disp, 1, 2);
    SH1106_PrintString(disp, "Watering!");
    SH1106_SetCursor(disp, 3, 2);
    SH1106_PrintString(disp, "Time left:");
    return SH1106_OK;
}

sh1106_status_t LCD_SoakingScreen(sh1106_handle_t *disp){
	uint16_t data_index = 0;
	for (uint8_t page = 0; page < 8; page++) {
		SH1106_SetCursor(disp, page, 64);
		for (uint8_t col = 0; col < 64; col++) {
			SH1106_SendData(disp, WaterDrop_Bitmap[data_index]);
			data_index++;
		}
	}
    SH1106_SetCursor(disp, 2, 2);
    SH1106_PrintString(disp, "Current soil ");
    SH1106_SetCursor(disp, 3, 2);
    SH1106_PrintString(disp, "moisture ");
    SH1106_SetCursor(disp, 4, 2);
    SH1106_PrintString(disp, "level: ");
	return SH1106_OK;
}

sh1106_status_t LCD_PrintDetailsScreen(sh1106_handle_t *lcd, uint8_t volts, uint8_t cents, uint8_t batt_p, int16_t time){
	uint16_t data_index = 0;
	for (uint8_t page = 0; page < 8; page++) {
		SH1106_SetCursor(lcd, page, 64);
		for (uint8_t col = 0; col < 64; col++) {
			SH1106_SendData(lcd, Battery_Bitmap[data_index]);
			data_index++;
		}
	}
    SH1106_SetCursor(lcd, 1, 2);
    SH1106_PrintString(lcd, "Last ");
    SH1106_SetCursor(lcd, 2, 2);
    SH1106_PrintString(lcd, "watered: ");
    char lcd_buffer[20];
	snprintf(lcd_buffer, sizeof(lcd_buffer), "%dh ago", time);
	SH1106_SetCursor(lcd, 3, 2);
	SH1106_PrintString(lcd, lcd_buffer);
	snprintf(lcd_buffer, sizeof(lcd_buffer), "Bat:%u.%02uV %u%%", volts, cents, batt_p);
	SH1106_SetCursor(lcd, 5, 2);
	SH1106_PrintString(lcd, lcd_buffer);
	return SH1106_OK;
}

sh1106_status_t LCD_PrintDataScreen(sh1106_handle_t *lcd, uint32_t vpd_pa, const char* status_msg){
	char lcd_buffer[20];
	
	SH1106_SetCursor(lcd, 1, 2);
	SH1106_PrintString(lcd, "Light intensity: ");

	
	SH1106_SetCursor(lcd, 3, 2);
	SH1106_PrintString(lcd, "VPD: ");
	
	// Convert Pa to string (e.g. 1234 Pa -> 1.23 kPa)
	uint32_t vpd_int = vpd_pa / 1000;
	uint32_t vpd_frac = (vpd_pa % 1000) / 10;
	snprintf(lcd_buffer, sizeof(lcd_buffer), "%lu.%02lu kPa", vpd_int, vpd_frac);
	
	SH1106_SetCursor(lcd, 4, 2);
	SH1106_PrintString(lcd, lcd_buffer);
	
	SH1106_SetCursor(lcd, 6, 2);
	SH1106_PrintString(lcd, "Status:");
	
	SH1106_SetCursor(lcd, 7, 2);
	SH1106_PrintString(lcd, status_msg);

	return SH1106_OK;
}

sh1106_handle_t lcd_screen = {
	.i2c_address = 0x3C,
	.is_initialized = 0
};
