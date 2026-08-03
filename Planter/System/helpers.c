#include "helpers.h"
#include "plants.h"
#include <stdio.h>
#include "AppLogic.h"
#include "sht4x.h"
#include "light_sens.h"
#include "tsl25911_shim.h"

// -------------------------------------------------------- variables ----------------------------------------------
extern I2C_HandleTypeDef hi2c1;
extern RTC_HandleTypeDef hrtc;
extern ADC_HandleTypeDef hadc1;

// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */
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

	//	Save 16-bit values
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_CALIB_MIN, sensor->calib_min);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_CALIB_MAX, sensor->calib_max);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_WTR_PT, (uint16_t)sensor->watering_point);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_WTR_T, (uint16_t)sensor->watering_time);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_ADDR_PLANT_IDX, (uint16_t)sensor->plant_index);

	//	Save 32-bit values
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, FLASH_ADDR_LAST_WTR, sensor->last_watering);

	HAL_FLASH_Lock();
}

void Load_From_Flash(sensor_handle_t *sensor) {

    // Read data
    uint16_t saved_calib_min = *(__IO uint16_t*)FLASH_ADDR_CALIB_MIN;
    uint16_t saved_calib_max = *(__IO uint16_t*)FLASH_ADDR_CALIB_MAX;
    uint8_t saved_wtr_pt = (uint8_t)(*(__IO uint16_t*)FLASH_ADDR_WTR_PT);
    uint8_t saved_wtr_t = (uint8_t)(*(__IO uint16_t*)FLASH_ADDR_WTR_T);
    uint8_t saved_plant_idx = (uint8_t)(*(__IO uint16_t*)FLASH_ADDR_PLANT_IDX);
    if (saved_plant_idx >= NUM_PLANT_PROFILES) {
        saved_plant_idx = 0;
    }
    uint32_t saved_last_wtr = *(__IO uint32_t*)FLASH_ADDR_LAST_WTR;

    // SANITY CHECK - Check if memory is cleared (0xFFFF)
    if (saved_calib_min == 0xFFFF && saved_calib_max == 0xFFFF) {

    	//	First load (default values)
        sensor->calib_min = 1400;
        sensor->calib_max = 4065;
        sensor->watering_point = 30;
        sensor->watering_time = 3;
        sensor->plant_index = 0;
        sensor->last_watering = (hrtc.Instance->CNTH << 16) | hrtc.Instance->CNTL;

    } else {
    	//	If memory has data - load
        sensor->calib_min = saved_calib_min;
        sensor->calib_max = saved_calib_max;
        sensor->watering_point = saved_wtr_pt;
        sensor->watering_time = saved_wtr_t;
        sensor->plant_index = saved_plant_idx;
        if (saved_last_wtr == 0xFFFFFFFF || saved_last_wtr == 0) {
            sensor->last_watering = (hrtc.Instance->CNTH << 16) | hrtc.Instance->CNTL;
        } else {
            sensor->last_watering = saved_last_wtr;
        }
    }
}

//	Function fer setting STOP mode time
void Set_RTC_Alarm_Seconds(uint32_t seconds_to_sleep) {
    __HAL_RTC_ALARM_DISABLE_IT(&hrtc, RTC_IT_ALRA);									//	Stop alarm for configuration

    while ((hrtc.Instance->CRL & RTC_CRL_RTOFF) == (uint32_t)RESET) {}
    hrtc.Instance->CRL |= RTC_CRL_CNF;

    uint32_t current_counter = (hrtc.Instance->CNTH << 16) | hrtc.Instance->CNTL;	//	Read 32-bit RTC counter
    uint32_t alarm_time = current_counter + seconds_to_sleep;						//	Set alarm time
    hrtc.Instance->ALRH = (alarm_time >> 16);										//	Save alarm to RTC reg.
    hrtc.Instance->ALRL = (alarm_time & 0xFFFF);

    hrtc.Instance->CRL &= ~RTC_CRL_CNF;
    while ((hrtc.Instance->CRL & RTC_CRL_RTOFF) == (uint32_t)RESET) {}

    __HAL_RTC_ALARM_CLEAR_FLAG(&hrtc, RTC_FLAG_ALRAF);								//	Clear alarm flag
    __HAL_RTC_EXTI_CLEAR_FLAG(RTC_EXTI_LINE_ALARM_EVENT);							//	Clear EXTI line int. flag

    __HAL_RTC_ALARM_EXTI_ENABLE_IT();
    __HAL_RTC_ALARM_EXTI_ENABLE_RISING_EDGE();

    __HAL_RTC_ALARM_ENABLE_IT(&hrtc, RTC_IT_ALRA);									//	Enable interrupt - ready for STOP mode
}

uint32_t Get_RTC_Counter(void) {
    return (hrtc.Instance->CNTH << 16) | hrtc.Instance->CNTL;
}

/* Saves current RTC timestamp to sensor struct */
void Save_RTC_Timestamp(sensor_handle_t *sensor){
	/* In STM32F1 RTC counter is devided into two 16-bit registers */
	uint32_t high = hrtc.Instance->CNTH;
	uint32_t low  = hrtc.Instance->CNTL;

	sensor->last_watering = (high << 16) | low;
}

/* Returns time (hours) difference between saved and current RTC counter */
uint32_t Get_Last_Watering(sensor_handle_t *sensor){
	uint32_t high = hrtc.Instance->CNTH;
	uint32_t low  = hrtc.Instance->CNTL;
	uint32_t current_counter = (high << 16) | low;

	if (current_counter < sensor->last_watering){
		return 0;
	}

	uint32_t passed_time = current_counter - sensor->last_watering;
	return (passed_time/3600);
}

uint16_t Get_BatteryLevel(void){
	uint32_t raw_value = 0;
	uint16_t v_bat = 0;

	/* Get ADC value from voltage devider point */
	HAL_ADCEx_InjectedStart(&hadc1);
	if (HAL_ADCEx_InjectedPollForConversion(&hadc1, 100) == HAL_OK) {
		raw_value = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1);
	}
	HAL_ADCEx_InjectedStop(&hadc1);

	/* Mapping to voltage value saved in uint16_t ,  ex: v_bat = 446 = 4,46V, with rounding */
	/* Callibration factor: 660 * 449(real val) / 460(measured val) = 644*/
	v_bat = (((uint16_t)raw_value * 644) + (4095/2)) / 4095;

	return v_bat;
}

//	Powers on sensors and calibrates ADC
void Sensors_PowerUp(void) {
	HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_SET);
	osDelay(100); // Give time for sensors to stabilize

	HAL_ADCEx_Calibration_Start(&hadc1);
	__HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
}

//	Powers off sensors
void Sensors_PowerDown(void) {
	HAL_ADC_Stop(&hadc1);
	__HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
	HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_RESET);
}

/*
 * Details screen can be opened while in NORMAL_RUN, user needs to click BUTTON_B.
 * BUTTON_B click closes details screen and device is back in NORMAL_RUN loop.
 *
 */
void AppLogic_DetailsScreen(sensor_handle_t *sens, sh1106_handle_t *lcd){
	/* Trigger ADC read for battery voltage and calculate battery percentage */
	uint16_t batt = Get_BatteryLevel();		// Returns 3 digits
	uint8_t volts = batt / 100;
	uint8_t cents = batt % 100;

	/* Get last saved RTC value while device was watering, calculate passed time */
	int16_t time_h = (int16_t)Get_Last_Watering(sens);

	SH1106_Clear(lcd);
	LCD_PrintDetailsScreen(lcd, volts, cents, time_h);

	while(1){
		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin) ||
		   is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin) ||
		   is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			SH1106_Clear(lcd);
			break;
		}
		osDelay(50);
	}
}

void AppLogic_LightLuxScreen(sh1106_handle_t *lcd){
	SH1106_Clear(lcd);
	SH1106_SetCursor(lcd, 1, 10);
	SH1106_PrintString(lcd, "Light Sensor");
	SH1106_SetCursor(lcd, 3, 20);
	SH1106_PrintString(lcd, "Intensity:");

	uint32_t last_print = 0;

	while(1){
		if (HAL_GetTick() - last_print > 500) {
			char buf[32];
			snprintf(buf, sizeof(buf), "  %lu lx  ", tsl25911.lux);
			SH1106_SetCursor(lcd, 5, 20);
			SH1106_PrintString(lcd, buf);
			last_print = HAL_GetTick();
		}

		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin) ||
		   is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin) ||
		   is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			SH1106_Clear(lcd);
			break;
		}
		osDelay(50);
	}
}

/*
 * Data screen can be opened while in NORMAL_RUN, user needs to click BUTTON_A.
 * BUTTON_A click closes data screen and device is back in NORMAL_RUN loop.
 */
void AppLogic_DataScreen(sensor_handle_t *sens, sht_handle_t *air, sh1106_handle_t *lcd){

	SH1106_Clear(lcd);
	SH1106_SetCursor(lcd, 1, 10);
	SH1106_PrintString(lcd, "24H Analysis");

	if (!analysis_ready) {
		SH1106_SetCursor(lcd, 3, 2);
		SH1106_PrintString(lcd, "Wait for first");
		SH1106_SetCursor(lcd, 4, 2);
		SH1106_PrintString(lcd, "24h cycle to");
		SH1106_SetCursor(lcd, 5, 2);
		SH1106_PrintString(lcd, "see analysis.");
	} else {
		char light_res[16], temp_res[16], hum_res[16];
		Plants_Evaluate(sens->plant_index, light_res, temp_res, hum_res);

		char buf[32];
		snprintf(buf, sizeof(buf), "Light:%s", light_res);
		SH1106_SetCursor(lcd, 3, 0);
		SH1106_PrintString(lcd, buf);

		snprintf(buf, sizeof(buf), "Temp: %s", temp_res);
		SH1106_SetCursor(lcd, 5, 0);
		SH1106_PrintString(lcd, buf);

		snprintf(buf, sizeof(buf), "Hum: %s", hum_res);
		SH1106_SetCursor(lcd, 7, 0);
		SH1106_PrintString(lcd, buf);
	}

	/* Wait for button press to quit */
	while(1){
		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin) ||
		   is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin)){
			SH1106_Clear(lcd);
			break;
		}
		if (is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)) {
			AppLogic_LightLuxScreen(lcd);
			break;
		}
		osDelay(50);
	}
}




