#ifndef SH1106_H_
#define SH1106_H_

#include <stdint.h>

//		STATE DEFINITION
typedef enum {
	SH1106_OK       = 0x00,
	SH1106_ERR_I2C  = 0x01,
	SH1106_ERR_INIT = 0x02,
	SH1106_BUSY     = 0x03
} sh1106_status_t;

typedef struct {
	uint8_t i2c_address;		// lcd I2C address
	uint8_t is_initialized;		// is lcd set up flag
} sh1106_handle_t;

// ---------------------------------------------- functions ---------------------------------------
sh1106_status_t SH1106_SendCommand(sh1106_handle_t *disp, uint8_t cmd);
sh1106_status_t SH1106_SendData(sh1106_handle_t *disp, uint8_t data);
sh1106_status_t SH1106_Clear(sh1106_handle_t *disp);
sh1106_status_t SH1106_SetCursor(sh1106_handle_t *disp, uint8_t page, uint8_t col);
sh1106_status_t SH1106_PrintChar(sh1106_handle_t *disp, char c);
sh1106_status_t SH1106_PrintString(sh1106_handle_t *disp, const char *str);
sh1106_status_t SH1106_Init(sh1106_handle_t *disp);
sh1106_status_t SH1106_SetContrast(sh1106_handle_t *disp, uint8_t contrast);
sh1106_status_t SH1106_Sleep(sh1106_handle_t *disp);
sh1106_status_t SH1106_Wakeup(sh1106_handle_t *disp);

#endif /* SH1106_H_ */
