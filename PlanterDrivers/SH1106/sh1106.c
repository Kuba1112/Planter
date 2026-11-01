#include "sh1106.h"
#include "sh1106_shim.h"
#include "Lcd_graphics.h"

sh1106_status_t SH1106_SendCommand(sh1106_handle_t *disp, uint8_t cmd){
	if (sh1106_i2c_write_shim(disp, disp->i2c_address, 0x00, &cmd, 1) != 0) return SH1106_ERR_I2C;
	return SH1106_OK;
}

sh1106_status_t SH1106_SendData(sh1106_handle_t *disp, uint8_t data){
	if (sh1106_i2c_write_shim(disp, disp->i2c_address, 0x40, &data, 1) != 0) return SH1106_ERR_I2C;
	return SH1106_OK;
}

sh1106_status_t SH1106_Clear(sh1106_handle_t *disp){
	for(uint8_t page = 0; page < 8; page++){
		SH1106_SendCommand(disp, 0xB0 + page);
		SH1106_SendCommand(disp, 0x00);
		SH1106_SendCommand(disp, 0x10);

		for(uint8_t col = 0; col < 132; col++){
			SH1106_SendData(disp, 0x00);
		}
	}
	return SH1106_OK;
}

sh1106_status_t SH1106_Init(sh1106_handle_t *disp){
	uint8_t init_sequence[] = {
	        0xAE,
	        0xA8, 0x3F,
	        0xD3, 0x00,
	        0x40,
	        0xA1,
	        0xC8,
	        0xDA, 0x12,
	        0x81, 0x20,
	        0xA4,
	        0xA6,
	        0xD5, 0x50,
	        0xAD, 0x8B,
	        0xAF
	    };

	for(int i = 0; i < sizeof(init_sequence); i++){
		SH1106_SendCommand(disp, init_sequence[i]);
	}

	SH1106_Clear(disp);
	disp->is_initialized = 1;

	return SH1106_OK;
}

sh1106_status_t SH1106_SetContrast(sh1106_handle_t *disp, uint8_t contrast) {
	SH1106_SendCommand(disp, 0x81);
	SH1106_SendCommand(disp, contrast);
	return SH1106_OK;
}

sh1106_status_t SH1106_SetCursor(sh1106_handle_t *disp, uint8_t page, uint8_t col){
	SH1106_SendCommand(disp, 0xB0 + page);
	SH1106_SendCommand(disp, 0x00 | (col & 0x0F));
	SH1106_SendCommand(disp, 0x10 | ((col >> 4) & 0x0F));
	return SH1106_OK;
}

sh1106_status_t SH1106_PrintChar(sh1106_handle_t *disp, char c) {
    if (c < 32 || c > 127) return SH1106_ERR_I2C;
    uint8_t index = c - 32;
    for (uint8_t i = 0; i < 5; i++) {
        SH1106_SendData(disp, Font5x8[index][i]);
    }
    SH1106_SendData(disp, 0x00);
    return SH1106_OK;
}

sh1106_status_t SH1106_PrintString(sh1106_handle_t *disp, const char *str) {
    while (*str) {
        SH1106_PrintChar(disp, *str);
        str++;
    }
    return SH1106_OK;
}

sh1106_status_t SH1106_Sleep(sh1106_handle_t *disp) {
    return SH1106_SendCommand(disp, 0xAE);
}

sh1106_status_t SH1106_Wakeup(sh1106_handle_t *disp) {
    return SH1106_SendCommand(disp, 0xAF);
}
