// --------------------------------------------------- includes ---------------------------------------------------
#include "watering.h"
#include <stdio.h>
#include "helpers.h"
#include "AppLogic.h"
#include "main.h"
// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
 * ---------------STATIC FUNCTIONS -------------------
 * --------------------------------------------------- */
extern volatile uint8_t adc_read_flag;
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim2;

static void Watering_SoakingDelay(sensor_handle_t *sens, lcd_handle_t *lcd){

	LCD_SoakingScreen(lcd);

	uint32_t start_time = HAL_GetTick();
	uint32_t stabilization_ms = STABILIZATION_TIME*1000;

	while((HAL_GetTick() - start_time) <= stabilization_ms){

		if(adc_read_flag == 1){
			adc_read_flag = 0;
			uint32_t adc_raw_value = HAL_ADC_GetValue(&hadc1);
			hum_get_p(sens, adc_raw_value);
		}

		LCD_PrintHum(lcd, sens->hum_p, 5, 2);
		HAL_Delay(100);
	}

	LCD_Clear(lcd);
}

__attribute__((unused)) static void Watering_PumpOnDelay(sensor_handle_t *sens, lcd_handle_t *lcd){

	//	Delay animation
	LCD_WateringScreen(lcd);
	for(int i = sens->watering_time; i>=0; i--){
		char lcd_buffer[16];
		snprintf(lcd_buffer, sizeof(lcd_buffer), "%d s ", i);

	    LCD_SetCursor(lcd, 4, 2);
	    LCD_PrintString(lcd, lcd_buffer);

	    HAL_Delay(1000);
	}
	LCD_Clear(lcd);

}

/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */

//		returns humidity percentage
void hum_get_p(sensor_handle_t *sensor, uint16_t raw_val){

	sensor->hum_raw = raw_val;

	if(raw_val <= sensor->calib_min){
		sensor->hum_p = 100;
		return;
	}
	if(raw_val >= sensor->calib_max){
		sensor->hum_p = 0;
		return;
	}

	uint32_t numerator = (sensor->calib_max - raw_val) * 100;
	uint32_t denominator = (sensor->calib_max - sensor->calib_min);

	if (denominator == 0) {
		sensor->hum_p = 0;
	    return;
	}

	sensor->hum_p = (uint16_t)(numerator / denominator);

}

uint16_t watering_point_get_raw(sensor_handle_t *sensor){
	uint16_t range = sensor->calib_max - sensor->calib_min;

	uint16_t raw_val = sensor->calib_max - (((uint32_t)sensor->watering_point * range) / 100);

	return raw_val;
}

/*	Function responsible for watering plant to appropriate level:
 *  1. Pump on
 * 	2. Wait for water to soak in moisture (sensor value stabilized)
 * 	3. Check percentage level - if not fully watered -> repeat
 */
void Watering_StartProcedure(sensor_handle_t *sens, lcd_handle_t *lcd){
	uint8_t water_good_flag = 0;

	while(water_good_flag == 0){
		//	Water pump ON
		LCD_WateringScreen(lcd);
		HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_4);

		//	Soft start 500ms to avoid interferences
		for(uint16_t power = 0; power <= 700; power += 10){
			__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, power);
			HAL_Delay(15);
		}

		//	Watering delay
//		Watering_PumpOnDelay(sens, lcd);
		HAL_Delay(sens->watering_time*1000);

		//	Water pump OFF
		__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
		HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_4);
		LCD_Clear(lcd);

		// Soaking delay
		Watering_SoakingDelay(sens, lcd);

		// Check value again
		if(sens->hum_p >= WATER_GOOD_LEVEL){
			water_good_flag = 1;
		}
	}

	/* Get new timestamp */
	Save_RTC_Timestamp(sens);

	/* Save timestamp */
	__disable_irq();
	//	Update all to flash
	Save_To_Flash(sens);
	__enable_irq();
}


/*
 * ==============================	INIT	==============================
 */

sensor_handle_t sensor = {

	.hum_raw = 0,				//	raw ADC sensor value
	.hum_p = 0,					//	ADC value converted to 0-100 scale

	.calib_min = 0,
	.calib_max = 4095,

	.watering_point = 50,
	.watering_time = 3,

	.last_watering = 0,
};










