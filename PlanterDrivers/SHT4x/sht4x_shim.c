#include "sht4x_shim.h"
#include "stm32f1xx_hal.h"
#include "AppLogic.h"

extern I2C_HandleTypeDef hi2c1;

int8_t sht4x_i2c_write_cmd_shim(void *dptr, uint8_t dev_addr, uint8_t cmd) {
    if (i2c_mutex != NULL) osMutexAcquire(i2c_mutex, osWaitForever);
    int8_t ret = -1;
    if (HAL_I2C_Master_Transmit(&hi2c1, dev_addr << 1, &cmd, 1, 100) == HAL_OK) {
        ret = 0;
    }
    if (i2c_mutex != NULL) osMutexRelease(i2c_mutex);
    return ret;
}

int8_t sht4x_i2c_read_data_shim(void *dptr, uint8_t dev_addr, uint8_t *data, uint16_t len) {
    if (i2c_mutex != NULL) osMutexAcquire(i2c_mutex, osWaitForever);
    int8_t ret = -1;
    if (HAL_I2C_Master_Receive(&hi2c1, dev_addr << 1, data, len, 100) == HAL_OK) {
        ret = 0;
    }
    if (i2c_mutex != NULL) osMutexRelease(i2c_mutex);
    return ret;
}

void sht4x_delay_shim(void *dptr, uint32_t ms) {
    HAL_Delay(ms);
}
