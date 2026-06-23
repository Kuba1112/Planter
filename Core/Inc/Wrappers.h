/**
 * @file    Wrappers.h
 * @brief   Wrapper functions needed for bme280 and lcd drivers implementation
 * @details
 *
 */

#ifndef INC_WRAPPERS_H_
#define INC_WRAPPERS_H_

// ---------------------------------------------- includes ----------------------------------------
#include <stdint.h>

// ---------------------------------------------- functions ---------------------------------------

// Wrapper functions for i2c communication
int8_t STM32_I2C_Read_Wrapper(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
int8_t STM32_I2C_Write_Wrapper(uint8_t dev_addr, uint16_t reg_addr, uint8_t *data, uint16_t len);
void STM32_Delay_Wrapper(uint32_t ms);

#endif /* INC_WRAPPERS_H_ */
