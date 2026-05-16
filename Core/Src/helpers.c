/*
 * helpers.c
 *
 *  Created on: Apr 23, 2026
 *      Author: kubal
 */

#include "helpers.h"

extern I2C_HandleTypeDef hi2c1;

extern RTC_HandleTypeDef hrtc;

void ScanI2C(void){

	  uint8_t found_addresses[10] = {0};
	  (void)found_addresses;
	  uint8_t device_count = 0;

	  for (uint8_t i = 1; i<128; i++){
		  HAL_StatusTypeDef result = HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(i << 1), 2, 10);

		  if (result == HAL_OK){
			  found_addresses[device_count] = i;
			  device_count++;
		  }
	  }

	  __NOP();
}

//	Buttons debouncing free (for buttons active-low)

uint8_t is_button_clicked(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin){

	//	Detect state-low
	if(HAL_GPIO_ReadPin(GPIOx, GPIO_Pin) == GPIO_PIN_RESET) {
		HAL_Delay(50);

		// Make sure it is a user click
		if(HAL_GPIO_ReadPin(GPIOx, GPIO_Pin) == GPIO_PIN_RESET) {

			// Wait for button release
			while(HAL_GPIO_ReadPin(GPIOx, GPIO_Pin) == GPIO_PIN_RESET);

			// Debounce delay
			HAL_Delay(50);

			return 1; // Approve button press
		}
	}

	return 0;
}


/*
 * 		SAVE & LOAD FROM EEPROM FUNCTIONS THAT WORK ON STM32F1
 * 		EMULATION OF EEPROM MEMORY IN FLASH MEMORY
 *
 */

//	Save function (with flash page delete)
void Save_To_Flash(sensor_handle_t *sensor){
	HAL_FLASH_Unlock();

	//	Delete page
	FLASH_EraseInitTypeDef EraseInitStruct;
	uint32_t PageError = 0;

	EraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;
	EraseInitStruct.PageAddress = FLASH_STORAGE_PAGE_ADDR;
	EraseInitStruct.NbPages = 1;

	if (HAL_FLASHEx_Erase(&EraseInitStruct, &PageError) != HAL_OK) {	// Check for page delete error
		HAL_FLASH_Lock();
		return;
	}

	//	Save new data (16-bit values)
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_CALIB_MIN, sensor->calib_min);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_CALIB_MAX, sensor->calib_max);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_WTR_PT, (uint16_t)sensor->watering_point);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_WTR_T, (uint16_t)sensor->watering_time);

	HAL_FLASH_Lock();
}

void Load_From_Flash(sensor_handle_t *sensor) {

    // Read data
    uint16_t saved_calib_min = *(__IO uint16_t*)FLASH_ADDR_CALIB_MIN;
    uint16_t saved_calib_max = *(__IO uint16_t*)FLASH_ADDR_CALIB_MAX;
    uint8_t saved_wtr_pt = (uint8_t)(*(__IO uint16_t*)FLASH_ADDR_WTR_PT);
    uint8_t saved_wtr_t = (uint8_t)(*(__IO uint16_t*)FLASH_ADDR_WTR_T);

    // SANITY CHECK - Check if memory is cleared (0xFFFF)
    if (saved_calib_min == 0xFFFF && saved_calib_max == 0xFFFF) {

    	//	First load (default values)
        sensor->calib_min = 1400;
        sensor->calib_max = 4065;
        sensor->watering_point = 30;
        sensor->watering_time = 3;

    } else {
    	//	If memory has data - load
        sensor->calib_min = saved_calib_min;
        sensor->calib_max = saved_calib_max;
        sensor->watering_point = saved_wtr_pt;
        sensor->watering_time = saved_wtr_t;
    }
}

//	Function fer setting STOP mode time
void Set_RTC_Alarm_Seconds(uint32_t seconds_to_sleep) {
    __HAL_RTC_ALARM_DISABLE_IT(&hrtc, RTC_IT_ALRA);									//	Stop alarm for configuration

    uint32_t current_counter = (hrtc.Instance->CNTH << 16) | hrtc.Instance->CNTL;	//	Read 32-bit RTC counter
    uint32_t alarm_time = current_counter + seconds_to_sleep;						//	Set alarm time
    hrtc.Instance->ALRH = (alarm_time >> 16);										//	Save alarm to RTC reg.
    hrtc.Instance->ALRL = (alarm_time & 0xFFFF);

    __HAL_RTC_ALARM_CLEAR_FLAG(&hrtc, RTC_FLAG_ALRAF);								//	Clear alarm flag
    __HAL_RTC_EXTI_CLEAR_FLAG(RTC_EXTI_LINE_ALARM_EVENT);							//	Clear EXTI line int. flag
    __HAL_RTC_ALARM_ENABLE_IT(&hrtc, RTC_IT_ALRA);									//	Enable interrupt - ready for STOP mode
}
