/*
 * AppLogic.c
 *
 *  Created on: May 16, 2026
 *      Author: kubal
 */


#include "AppLogic.h"
#include "LCD_Lib.h"
#include "BME280.h"
#include "watering.h"
#include "settings.h"
#include "helpers.h"

extern bme_handle_t bme280;
extern lcd_handle_t lcd_screen;
extern sensor_handle_t sensor;
extern TIM_HandleTypeDef htim3;
extern ADC_HandleTypeDef hadc1;

static uint32_t last_activity_time = 0;
static uint32_t last_bme_read = 0;

volatile SystemState_t CurrentState = STATE_NORMAL_RUN;
volatile uint8_t rtc_wakeup_flag = 0;

void AppLogic_Init(void) {
	Load_From_Flash(&sensor);

	LCD_Init(&lcd_screen);
	LCD_DrawBigCat(&lcd_screen, 30);

	bme_Init(&bme280);

    last_activity_time = HAL_GetTick();
    last_bme_read = HAL_GetTick();
}

void AppLogic_RunStateMachine(void) {
	  switch(CurrentState){

	  	  case STATE_NORMAL_RUN:
	  		static uint32_t last_bme_read = 0;

	  		//	Take bme meas with 2 sec interval
	  		if (HAL_GetTick() - last_bme_read > 2000) {

				bme_ForceMeasurement(&bme280);
				HAL_Delay(10);

				bme_ReadTemp(&bme280);
				bme_ReadHum(&bme280);

				last_bme_read = HAL_GetTick();
			}

			LCD_PrintTemp(&lcd_screen, bme280.tempCx100, 2, 2);
			LCD_PrintAirHum(&lcd_screen, bme280.air_hum, 3, 2);
			LCD_PrintHum(&lcd_screen, sensor.hum_p, 6, 2);

			HAL_Delay(50); // MAIN SCREEN REFRESH RATE

			//	60 seconds no activity -> device sleep
			if (HAL_GetTick() - last_activity_time > 60000){
				LCD_Sleep(&lcd_screen);
				HAL_SuspendTick();
				Set_RTC_Alarm_Seconds(15);
				CurrentState = STATE_SLEEP;
			}
			break;

	  	  case STATE_SLEEP:
	  		//	RTC wakeup for quick measurement
	  		if(rtc_wakeup_flag == 1){
	  			rtc_wakeup_flag = 0;

	  			HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_SET);		//	Sensor ON
	  			__HAL_TIM_SET_COUNTER(&htim3, 1989);											//	Timer triggers adc at counter 2000
	  			bme_ForceMeasurement(&bme280);													//	Trigger new bme read

	  			for(volatile int i=0; i<80000; i++);											//	DELAY LOOP (SysTick off)

	  			bme_ReadTemp(&bme280);															//	Read freash bme reg. values
	  			bme_ReadHum(&bme280);

	  			HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_RESET);	//	Sensor OFF


	  			Set_RTC_Alarm_Seconds(15);														//	Go back to sleep
	  		}

	  		HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

	  		break;


	  	  case STATE_WATERING:
	  		Pump_On(&sensor);

	  		HAL_SuspendTick();
	  		CurrentState = STATE_SLEEP;

	  		break;

	  	  case STATE_SETTINGS_MENU:
			settings_menu(&sensor, &lcd_screen);
			LCD_DrawBigCat(&lcd_screen, 30);

			last_activity_time = HAL_GetTick();
			CurrentState = STATE_NORMAL_RUN;

			break;
	  }
}

void AppLogic_UpdateActivityTime(void) {
    last_activity_time = HAL_GetTick();
}
