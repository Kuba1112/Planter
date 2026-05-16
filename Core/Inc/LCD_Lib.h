/*
 * LCD_Lib.h
 *
 *  Created on: Mar 21, 2026
 *      Author: kubal
 */

#ifndef SRC_LCD_LIB_H_
#define SRC_LCD_LIB_H_

#include <stdint.h>

//		POINTERS TO I2C READ/WRITE FUNCTIONS

typedef int8_t (*lcd_ReadPtr)(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
typedef int8_t (*lcd_WritePtr)(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);

//		OTHER FUMCTIONS POINTERS

typedef void(*lcd_Delay)(uint32_t delay);

//		LCD CONFIGURATION PARAMETERS

//typedef struct {
//
//
//} lcd_config_t;

typedef struct{
	uint8_t i2c_address;			// lcd I2C address

	lcd_ReadPtr read_reg;		// pointer to register read function

	lcd_WritePtr write_reg;	// pointer to register write function

	lcd_Delay delay_ms;

	uint8_t is_initialized;			// is lcd set up flag

} lcd_handle_t;

//		STATE DEFINITION

typedef enum {
	LCD_OK       	= 0x00,
	LCD_ERR_I2C  	= 0x01,
	LCD_ERR_INIT 	= 0x02,
	LCD_BUSY		= 0x03
} lcd_status_t;

//		FUNCTIONS PROTOTYPES
lcd_status_t LCD_Clear(lcd_handle_t *disp);

lcd_status_t LCD_SetCursor(lcd_handle_t *disp, uint8_t page, uint8_t col);

lcd_status_t LCD_PrintString(lcd_handle_t *disp, char *str);

lcd_status_t LCD_Init(lcd_handle_t *disp);

lcd_status_t LCD_DrawBigCat(lcd_handle_t *disp, uint8_t x_col);

lcd_status_t LCD_PrintTemp(lcd_handle_t *disp, int32_t tempC, uint8_t page, uint8_t col);

lcd_status_t LCD_PrintHum(lcd_handle_t *disp, uint8_t hum, uint8_t page, uint8_t col);

lcd_status_t LCD_PrintAirHum(lcd_handle_t *disp, uint8_t air_hum, uint8_t page, uint8_t col);

lcd_status_t LCD_Sleep(lcd_handle_t *disp);

lcd_status_t LCD_Wakeup(lcd_handle_t *disp);


extern lcd_handle_t lcd_screen;

#endif /* SRC_LCD_LIB_H_ */
