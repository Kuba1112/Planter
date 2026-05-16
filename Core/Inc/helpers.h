/*
 * helpers.h
 *
 *  Created on: Apr 23, 2026
 *      Author: kubal
 */

#ifndef INC_HELPERS_H_
#define INC_HELPERS_H_

#include "main.h"
#include <stdint.h>

#include "watering.h"

//	Application helpers functions

void ScanI2C(void);
uint8_t is_button_clicked(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);


//	FLASH data save

#define FLASH_STORAGE_PAGE_ADDR 0x0800FC00 						//	Address of last flash page

#define FLASH_ADDR_CALIB_MIN  (FLASH_STORAGE_PAGE_ADDR + 0x00)	//	Variables data offsets (2 bytes each)
#define FLASH_ADDR_CALIB_MAX  (FLASH_STORAGE_PAGE_ADDR + 0x02)
#define FLASH_ADDR_WTR_PT     (FLASH_STORAGE_PAGE_ADDR + 0x04)
#define FLASH_ADDR_WTR_T      (FLASH_STORAGE_PAGE_ADDR + 0x06)

//	Save  &	Load Functions
void Save_To_Flash(sensor_handle_t *sensor);
void Load_From_Flash(sensor_handle_t *sensor);


//	DEEP SLEEP FUNCTIONS
void Set_RTC_Alarm_Seconds(uint32_t seconds_to_sleep);

#endif /* INC_HELPERS_H_ */
