#include "bme280_shim.h"
#include "stm32f1xx_hal.h"

extern I2C_HandleTypeDef hi2c1;

int8_t bme280_i2c_read_shim(void *dptr, uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len) {
    if (HAL_I2C_Mem_Read(&hi2c1, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT, data, len, 100) == HAL_OK) {
        return 0;
    }
    return -1;
}

int8_t bme280_i2c_write_shim(void *dptr, uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len) {
    if (HAL_I2C_Mem_Write(&hi2c1, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT, data, len, 100) == HAL_OK) {
        return 0;
    }
    return -1;
}

void bme280_delay_shim(void *dptr, uint32_t ms) {
    HAL_Delay(ms);
}
