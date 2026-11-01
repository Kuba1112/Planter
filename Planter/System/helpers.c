#include "helpers.h"
#include "plants.h"
#include <stdio.h>
#include "AppLogic.h"
#include "sht4x.h"
#include "light_sens.h"
#include "tsl25911_shim.h"
#include "../BLE/ble_bthome.h"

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

	//	Save 32-bit values (strictly 4-byte aligned)
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, FLASH_ADDR_LAST_WTR, sensor->last_watering);
	HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, FLASH_ADDR_BLE_COUNTER, BLE_GetSavedFlashEpoch());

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
        sensor->last_watering = Get_RTC_Counter();

    } else {
    	//	If memory has data - load
        sensor->calib_min = saved_calib_min;
        sensor->calib_max = saved_calib_max;
        sensor->watering_point = saved_wtr_pt;
        sensor->watering_time = saved_wtr_t;
        sensor->plant_index = saved_plant_idx;
        if (saved_last_wtr == 0xFFFFFFFF || saved_last_wtr == 0) {
            sensor->last_watering = Get_RTC_Counter();
        } else {
            sensor->last_watering = saved_last_wtr;
        }
    }
}

//	Function fer setting STOP mode time
void Set_RTC_Alarm_Seconds(uint32_t seconds_to_sleep) {
    __HAL_RTC_ALARM_DISABLE_IT(&hrtc, RTC_IT_ALRA);									//	Stop alarm for configuration

    uint32_t current_counter = Get_RTC_Counter();	//	Read 32-bit RTC counter BEFORE entering config mode!
    uint32_t alarm_time = current_counter + seconds_to_sleep;						//	Set alarm time

    while ((hrtc.Instance->CRL & RTC_CRL_RTOFF) == (uint32_t)RESET) {}
    hrtc.Instance->CRL |= RTC_CRL_CNF;

    hrtc.Instance->ALRH = (alarm_time >> 16);										//	Save alarm to RTC reg.
    hrtc.Instance->ALRL = (alarm_time & 0xFFFF);

    hrtc.Instance->CRL &= ~RTC_CRL_CNF;
    while ((hrtc.Instance->CRL & RTC_CRL_RTOFF) == (uint32_t)RESET) {}

    __HAL_RTC_ALARM_CLEAR_FLAG(&hrtc, RTC_FLAG_ALRAF);								//	Clear alarm flag
    __HAL_RTC_EXTI_CLEAR_FLAG(RTC_EXTI_LINE_ALARM_EVENT);							//	Clear EXTI line int. flag
    HAL_NVIC_ClearPendingIRQ(RTC_Alarm_IRQn);

    __HAL_RTC_ALARM_EXTI_ENABLE_IT();
    __HAL_RTC_ALARM_EXTI_ENABLE_RISING_EDGE();

    __HAL_RTC_ALARM_ENABLE_IT(&hrtc, RTC_IT_ALRA);									//	Enable interrupt - ready for STOP mode
}

/*
 * Maximum simple and robust sleep method. Completely bypasses FreeRTOS tickless idle bugs.
 */
void System_Sleep(uint32_t seconds_to_sleep) {
    Set_RTC_Alarm_Seconds(seconds_to_sleep);
    
    // Suspend SysTick to prevent FreeRTOS waking us up immediately 
    HAL_SuspendTick();
    SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;

    // Clear any pending EXTI flags right before sleep
    __HAL_RTC_ALARM_EXTI_CLEAR_FLAG();
    HAL_NVIC_ClearPendingIRQ(RTC_Alarm_IRQn);
    
    // Enter STOP mode
    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);
    
    // Re-enable SysTick
    SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
    HAL_ResumeTick();
}

/* 
 * FIX FOR STM32F1 RTC ALARM INFINITE LOOP:
 * The HAL library's RTC_Alarm_IRQHandler attempts to clear the ALRAF flag using a macro that DOES NOT wait 
 * for the RTOFF bit. On STM32F1, this causes the write to be silently ignored.
 * The EXTI line 17 then constantly re-triggers, freezing the MCU in an infinite ISR loop (2.2mA).
 * We use this callback to forcefully and correctly clear the flag.
 */
void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *hrtc)
{
    // Czekaj na gotowość rejestrów RTC do zapisu
    uint32_t timeout = 0x1FFFF;
    while (((RTC->CRL & RTC_CRL_RTOFF) == (uint32_t)RESET) && (--timeout)) {}
    
    // Ręczne czyszczenie flagi alarmu w RTC
    RTC->CRL &= ~RTC_CRL_ALRF;
    
    // Czekaj na zapis
    timeout = 0x1FFFF;
    while (((RTC->CRL & RTC_CRL_RTOFF) == (uint32_t)RESET) && (--timeout)) {}
    
    // Wyczyszczenie EXTI Line 17 (RTC Alarm)
    __HAL_RTC_ALARM_EXTI_CLEAR_FLAG();
}

uint32_t Get_RTC_Counter(void) {
    // Clear RSF to ensure we read a newly synchronized value
    hrtc.Instance->CRL &= ~RTC_CRL_RSF;
    uint32_t timeout = 0x1FFFF;
    while (((hrtc.Instance->CRL & RTC_CRL_RSF) == (uint32_t)RESET) && (--timeout)) {}

    uint32_t high1, low, high2;
    do {
        high1 = hrtc.Instance->CNTH;
        low   = hrtc.Instance->CNTL;
        high2 = hrtc.Instance->CNTH;
    } while (high1 != high2);
    return (high1 << 16) | low;
}

/* Saves current RTC timestamp to sensor struct */
void Save_RTC_Timestamp(sensor_handle_t *sensor){
	sensor->last_watering = Get_RTC_Counter();
}

/* Returns time (hours) difference between saved and current RTC counter */
uint32_t Get_Last_Watering(sensor_handle_t *sensor){
	uint32_t current_counter = Get_RTC_Counter();

	if (current_counter < sensor->last_watering){
		return 0;
	}

	uint32_t passed_time = current_counter - sensor->last_watering;
	return (passed_time/3600);
}

static uint16_t ADC_SampleChannelAverage(uint32_t channel, uint8_t samples_count) {
	ADC_ChannelConfTypeDef sConfig = {0};
	sConfig.Channel = channel;
	sConfig.Rank = ADC_REGULAR_RANK_1;
	sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5; // 239.5 cycles for high impedance & VREFINT settling
	HAL_ADC_ConfigChannel(&hadc1, &sConfig);

	// Discard first conversion after channel switch
	HAL_ADC_Start(&hadc1);
	HAL_ADC_PollForConversion(&hadc1, 10);
	(void)HAL_ADC_GetValue(&hadc1);

	uint32_t sum = 0;
	uint8_t valid = 0;
	for (uint8_t i = 0; i < samples_count; i++) {
		HAL_ADC_Start(&hadc1);
		if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
			sum += HAL_ADC_GetValue(&hadc1);
			valid++;
		}
	}

	if (valid > 0) {
		return (uint16_t)(sum / valid);
	}
	return 0;
}

uint16_t Get_BatteryLevel(void){
	// 1. Measure internal precision bandgap reference (VREFINT = 1200 mV)
	uint16_t vref_raw = ADC_SampleChannelAverage(ADC_CHANNEL_VREFINT, 32);

	// 2. Measure battery voltage divider (PA2 - ADC Channel 2, 1M + 1M divider)
	uint16_t bat_raw = ADC_SampleChannelAverage(ADC_CHANNEL_2, 32);

	// 3. Restore ADC to Channel 7 (Soil Moisture)
	ADC_ChannelConfTypeDef sConfig = {0};
	sConfig.Channel = ADC_CHANNEL_7;
	sConfig.Rank = ADC_REGULAR_RANK_1;
	sConfig.SamplingTime = ADC_SAMPLETIME_41CYCLES_5;
	HAL_ADC_ConfigChannel(&hadc1, &sConfig);

	if (vref_raw == 0) {
		return 0;
	}

	// Method B: Independent of VDDA fluctuations (1M + 1M divider ratio = 2.0, VREFINT = 1200 mV)
	// V_BAT_mV = (2 * 1200 * bat_raw) / vref_raw = (2400 * bat_raw) / vref_raw
	// V_BAT_centi = (240 * bat_raw + (vref_raw / 2)) / vref_raw  (e.g. returns 397 for 3.97V)
	uint32_t v_bat = ((uint32_t)bat_raw * 240 + (vref_raw / 2)) / vref_raw;

	return (uint16_t)v_bat;
}

// -------------------------------------------------- Li-Po SoC Piecewise LUT -----------------------
typedef struct {
    uint16_t voltage_mv;
    uint8_t  soc_percent;
} lipo_lut_t;

static const lipo_lut_t LIPO_SOC_TABLE[] = {
    { 4180, 100 },
    { 4100,  90 },
    { 4000,  80 },
    { 3900,  65 },
    { 3800,  45 },
    { 3700,  20 },
    { 3600,  10 },
    { 3500,   5 },
    { 3300,   0 }
};

#define LIPO_LUT_SIZE (sizeof(LIPO_SOC_TABLE) / sizeof(LIPO_SOC_TABLE[0]))

uint8_t Battery_VoltageToPercent(uint16_t voltage_centi) {
    uint16_t mv = voltage_centi * 10;

    if (mv >= LIPO_SOC_TABLE[0].voltage_mv) {
        return 100;
    }
    if (mv <= LIPO_SOC_TABLE[LIPO_LUT_SIZE - 1].voltage_mv) {
        return 0;
    }

    for (size_t i = 0; i < LIPO_LUT_SIZE - 1; i++) {
        if (mv >= LIPO_SOC_TABLE[i + 1].voltage_mv) {
            uint16_t v_high = LIPO_SOC_TABLE[i].voltage_mv;
            uint16_t v_low  = LIPO_SOC_TABLE[i + 1].voltage_mv;
            uint8_t  soc_high = LIPO_SOC_TABLE[i].soc_percent;
            uint8_t  soc_low  = LIPO_SOC_TABLE[i + 1].soc_percent;

            uint32_t soc = soc_low + ((uint32_t)(mv - v_low) * (soc_high - soc_low)) / (v_high - v_low);
            return (uint8_t)soc;
        }
    }
    return 0;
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
 * Returns 1 if the screen was left because of user inactivity (INACTIVITY_TIME),
 * 0 if it was closed with a button.
 */
uint8_t AppLogic_DetailsScreen(sensor_handle_t *sens, sh1106_handle_t *lcd){
	/* Trigger ADC read for battery voltage and calculate battery percentage */
	uint16_t batt = Get_BatteryLevel();		// Returns 3 digits (e.g. 397 for 3.97V)
	uint8_t volts = batt / 100;
	uint8_t cents = batt % 100;
	uint8_t batt_p = Battery_VoltageToPercent(batt);

	/* Get last saved RTC value while device was watering, calculate passed time */
	int16_t time_h = (int16_t)Get_Last_Watering(sens);

	SH1106_Clear(lcd);
	LCD_PrintDetailsScreen(lcd, volts, cents, batt_p, time_h);

	uint32_t opened_at = HAL_GetTick();
	while(1){
		// Leave on inactivity so the screen cannot keep the device from sleeping
		if ((HAL_GetTick() - opened_at) > (INACTIVITY_TIME * 1000)) {
			SH1106_Clear(lcd);
			return 1;
		}
		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin) ||
		   is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin) ||
		   is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			SH1106_Clear(lcd);
			return 0;
		}
		osDelay(50);
	}
}

/*
 * Returns 1 if the screen was left because of user inactivity (INACTIVITY_TIME),
 * 0 if it was closed with a button.
 */
uint8_t AppLogic_LightLuxScreen(sh1106_handle_t *lcd){
	SH1106_Clear(lcd);
	SH1106_SetCursor(lcd, 1, 10);
	SH1106_PrintString(lcd, "Light Sensor");
	SH1106_SetCursor(lcd, 3, 20);
	SH1106_PrintString(lcd, "Intensity:");

	uint32_t last_print = 0;
	uint32_t opened_at = HAL_GetTick();

	while(1){
		// Leave on inactivity so the screen cannot keep the device from sleeping
		if ((HAL_GetTick() - opened_at) > (INACTIVITY_TIME * 1000)) {
			SH1106_Clear(lcd);
			return 1;
		}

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
			return 0;
		}
		osDelay(50);
	}
}

/*
 * Data screen can be opened while in NORMAL_RUN, user needs to click BUTTON_A.
 * BUTTON_A click closes data screen and device is back in NORMAL_RUN loop.
 * Returns 1 if the screen was left because of user inactivity (INACTIVITY_TIME),
 * 0 if it was closed with a button.
 */
uint8_t AppLogic_DataScreen(sensor_handle_t *sens, sht_handle_t *air, sh1106_handle_t *lcd){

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
		Plants_Evaluate(sens->plant_index, &last_day_stats, light_res, temp_res, hum_res);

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

	/* Wait for button press to quit, or leave on inactivity so the screen
	 * cannot keep the device from going to sleep */
	uint32_t opened_at = HAL_GetTick();
	while(1){
		if ((HAL_GetTick() - opened_at) > (INACTIVITY_TIME * 1000)) {
			SH1106_Clear(lcd);
			return 1;
		}
		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin) ||
		   is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin)){
			SH1106_Clear(lcd);
			return 0;
		}
		if (is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)) {
			return AppLogic_LightLuxScreen(lcd);
		}
		osDelay(50);
	}
}




