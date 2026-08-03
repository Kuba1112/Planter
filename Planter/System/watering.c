// --------------------------------------------------- includes ---------------------------------------------------
#include "watering.h"
#include <stdio.h>
#include "helpers.h"
#include "AppLogic.h"
#include "main.h"

// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
// ---------------------------------------------------
 * ---------------STATIC FUNCTIONS -------------------
 * --------------------------------------------------- */
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim2;

static void Watering_SoakingDelay(sensor_handle_t *sens, sh1106_handle_t *lcd){

	LCD_SoakingScreen(lcd);

	uint32_t start_time = HAL_GetTick();
	uint32_t stabilization_ms = STABILIZATION_TIME*1000;

	while((HAL_GetTick() - start_time) <= stabilization_ms){
		Sensors_PowerUp();

		uint32_t sum = 0;
		uint8_t valid_reads = 0;
		for(int i = 0; i < 16; i++) {
			HAL_ADC_Start(&hadc1);
			if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
				sum += HAL_ADC_GetValue(&hadc1);
				valid_reads++;
			}
		}

		if (valid_reads > 0) {
			uint32_t adc_raw_value = sum / valid_reads;
			hum_get_p(sens, adc_raw_value);
		}

		Sensors_PowerDown();

		LCD_PrintHum(lcd, sens->hum_p, 5, 2);
		osDelay(800);
	}

	SH1106_Clear(lcd);
}

__attribute__((unused)) static void Watering_PumpOnDelay(sensor_handle_t *sens, sh1106_handle_t *lcd){

	//	Delay animation
	LCD_WateringScreen(lcd);
	for(int i = sens->watering_time; i>=0; i--){
		char lcd_buffer[16];
		snprintf(lcd_buffer, sizeof(lcd_buffer), "%d s ", i);

	    SH1106_SetCursor(lcd, 4, 2);
	    SH1106_PrintString(lcd, lcd_buffer);

	    osDelay(1000);
	}
	SH1106_Clear(lcd);

}

/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */

/*	Function responsible for watering plant to appropriate level:
 *  1. Pump on
 * 	2. Wait for water to soak in moisture (sensor value stabilized)
 * 	3. Check percentage level - if not fully watered -> repeat
 */
void Watering_StartProcedure(sensor_handle_t *sens, sh1106_handle_t *lcd){
	uint8_t water_good_flag = 0;

	while(water_good_flag == 0){
		//	Water pump ON
		LCD_WateringScreen(lcd);
		HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_4);

		//	Soft start to avoid power drops (ramping up to 999 for 100% duty cycle)
		for(uint16_t power = 0; power <= 999; power += 10){
			__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, power);
			osDelay(15);
		}

		//	Watering delay
//		Watering_PumpOnDelay(sens, lcd);
		osDelay(sens->watering_time*1000);

		//	Water pump OFF
		__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0);
		HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_4);
		SH1106_Clear(lcd);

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
