#include "sh1106_shim.h"
#include "stm32f1xx_hal.h"

extern I2C_HandleTypeDef hi2c1;

int8_t sh1106_i2c_write_shim(void *dptr, uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len) {
    // SH1106 usually expects Control byte (0x00 for command, 0x40 for data) as reg_addr, 
    // but looking at Lcd.c it uses I2C_Mem_Write.
    // Lcd.c originally passed 0x00 for command and 0x40 for data in 'reg_addr'.
    if (HAL_I2C_Mem_Write(&hi2c1, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT, data, len, 100) == HAL_OK) {
        return 0;
    }
    return -1;
}

void sh1106_delay_shim(void *dptr, uint32_t ms) {
    HAL_Delay(ms);
}
