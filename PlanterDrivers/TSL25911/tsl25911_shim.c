#include "tsl25911_shim.h"
#include "stm32f1xx_hal.h"

extern I2C_HandleTypeDef hi2c1;

int8_t tsl25911_i2c_write_reg_shim(uint8_t dev_addr, uint8_t reg, uint8_t data) {
    if (HAL_I2C_Mem_Write(&hi2c1, dev_addr << 1, reg, I2C_MEMADD_SIZE_8BIT, &data, 1, 100) == HAL_OK) {
        return 0;
    }
    return -1;
}

int8_t tsl25911_i2c_read_reg_shim(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len) {
    if (HAL_I2C_Mem_Read(&hi2c1, dev_addr << 1, reg, I2C_MEMADD_SIZE_8BIT, data, len, 100) == HAL_OK) {
        return 0;
    }
    return -1;
}

void tsl25911_delay_shim(uint32_t ms) {
    HAL_Delay(ms);
}
