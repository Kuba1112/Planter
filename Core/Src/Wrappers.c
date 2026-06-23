/*
 * Wrappers.c
 *
 *  Created on: May 16, 2026
 *      Author: kubal
 */

#include "Wrappers.h"
#include "main.h"

// -------------------------------------------------------- functions ----------------------------------------------

//		WRAPPER FUNCTIONS FOR STM32

int8_t STM32_I2C_Read_Wrapper(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len){
	extern I2C_HandleTypeDef hi2c1;

	if(HAL_I2C_Mem_Read(&hi2c1, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT , data, len, 100) == HAL_OK){
		return 0;
	}
	return -1;
}

int8_t STM32_I2C_Write_Wrapper(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len) {
    extern I2C_HandleTypeDef hi2c1;
    if (HAL_I2C_Mem_Write(&hi2c1, dev_addr << 1, reg_addr, I2C_MEMADD_SIZE_8BIT , data, len, 100) == HAL_OK) {
        return 0;
    }
    return -1;
}

void STM32_Delay_Wrapper(uint32_t ms){
	HAL_Delay(ms);
}

