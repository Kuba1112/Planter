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

#include <stdio.h>


extern bme_handle_t bme280;
extern lcd_handle_t lcd_screen;
extern sensor_handle_t sensor;
extern TIM_HandleTypeDef htim3;
extern ADC_HandleTypeDef hadc1;
extern RTC_HandleTypeDef hrtc;

volatile SystemState_t CurrentState = STATE_NORMAL_RUN;
static uint32_t last_activity_time = 0;

//	FLAGS
volatile uint8_t bme_read_flag = 0;
volatile uint8_t user_wakeup_flag = 0;
volatile uint8_t adc_read_flag = 0;
volatile uint8_t rtc_wakeup_flag = 0;
volatile uint8_t user_settings_flag = 0;
volatile uint8_t user_details_flag = 0;

extern void SystemClock_Config(void);

/*
 * STATIC FUNCTIONS
 */

//	Enables ADC/Timer interrupt mode for NORMAL_RUN entry
static void AppLogic_PeripheralsINTEnable(void){
	HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_SET);
	HAL_Delay(100);

	HAL_ADCEx_Calibration_Start(&hadc1);
	__HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
	HAL_ADC_Start_IT(&hadc1);

	__HAL_TIM_SET_COUNTER(&htim3, 0);
	__HAL_TIM_CLEAR_IT(&htim3, TIM_IT_UPDATE);
	HAL_TIM_Base_Start_IT(&htim3);
}

//	Disables ADC/Timer interrupt mode for SLEEP/MENU/WATERING entry
static void AppLogic_PeripheralsINTDisable(void){
	HAL_TIM_Base_Stop_IT(&htim3);
	HAL_ADC_Stop_IT(&hadc1);
	__HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
	HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_RESET);
}

//	Enables ADC/Timer polling mode for RTC wakeup
static void AppLogic_PerpiheralsPollingEnable(void) {
	HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_SET);
	HAL_Delay(100);

	HAL_ADCEx_Calibration_Start(&hadc1);
	__HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
	HAL_ADC_Start(&hadc1);

	__HAL_TIM_SET_COUNTER(&htim3, 450);
	HAL_TIM_Base_Start(&htim3);
}

//	Disables ADC/Timer polling mode for deep sleep
static void AppLogic_PerpiheralsPollingDisable(void) {
	HAL_TIM_Base_Stop(&htim3);
	HAL_ADC_Stop(&hadc1);
	__HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOC | ADC_FLAG_AWD | ADC_FLAG_STRT);
	HAL_GPIO_WritePin(SENSOR_POWER_GPIO_Port, SENSOR_POWER_Pin, GPIO_PIN_RESET);
}

/*
 * Details screen can be opened while in NORMAL_RUN, user needs to click BUTTON_B.
 * BUTTON_B click closes details screen and device is back in NORMAL_RUN loop.
 *
 */
static void AppLogic_DetailsScreen(sensor_handle_t *sens, lcd_handle_t *lcd){

	/* Trigger ADC read for battery voltage and calculate battery percentage */
	uint16_t batt = Get_BatteryLevel();		// Returns 3 digits
	uint8_t volts = batt / 100;
	uint8_t cents = batt % 100;
	/* Get last saved RTC value while device was watering, calculate passed time */
	uint32_t time = (int16_t)Get_Last_Watering(sens);

	/* Print screen background, batt&time */
	LCD_Clear(lcd);
	LCD_PrintDetailsScreen(lcd, volts, cents, time);

	/* Wait for button press to quit */
	while(1){
		if(is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin)){
			LCD_Clear(lcd);
			LCD_LoadHomeScreen(&lcd_screen);
			last_activity_time = HAL_GetTick();
			break;
		}
	}
}


/*
 * 	Happens when:	- Device Start, - User wakeup button press
 *
 * 	LCD on, 2 seconds data refresh rate - BME/SENS INT mode
 */
static void AppLogic_NormalRunHandler(void){
	//	Timer interrupt for BME280 values read
	if (bme_read_flag == 1) {
		bme_read_flag = 0;
		bme_ForceMeasurement(&bme280);
		HAL_Delay(10);
		bme_ReadTemp(&bme280);
		bme_ReadHum(&bme280);
	}
	//	Timer interrupt for moisture sensor value read
	if (adc_read_flag == 1){
		adc_read_flag = 0;
		uint32_t adc_raw_value = HAL_ADC_GetValue(&hadc1);
		hum_get_p(&sensor, adc_raw_value);

		//	check for watering
		if(adc_raw_value > watering_point_get_raw(&sensor)){
			CurrentState = STATE_WATERING;
			return;
		}

	}

	//	Home screen data refresh
	LCD_PrintTemp(&lcd_screen, bme280.tempCx100, 2, 2);
	LCD_PrintAirHum(&lcd_screen, bme280.air_hum, 3, 2);
	LCD_PrintHum(&lcd_screen, sensor.hum_p, 6, 2);
	HAL_Delay(50);

	//	Polling for 60 seconds no activity -> device sleep
	if (HAL_GetTick() - last_activity_time > INACTIVITY_TIME*1000){
		LCD_Sleep(&lcd_screen);
		AppLogic_PeripheralsINTDisable();

		//	Go to sleep
		Set_RTC_Alarm_Seconds(15);
		CurrentState = STATE_SLEEP;
	}

	//	Check for settings menu open
	if (user_settings_flag == 1){
		user_settings_flag = 0;

		CurrentState = STATE_SETTINGS_MENU;
	}

	//	Check for details screen switch
	if(user_details_flag == 1){
		AppLogic_DetailsScreen(&sensor, &lcd_screen);
		user_details_flag = 0;
	}
}

/*
 * 	Happens when:	- No user activity for 60 seconds
 *
 * 	Display OFF, BME/SENS single-shot mode
 */
static void AppLogic_SleepModeHandler(void){

	//	wakeup button pressed
	if(user_wakeup_flag == 1){
		user_wakeup_flag = 0;

		AppLogic_PeripheralsINTEnable();
		LCD_Wakeup(&lcd_screen);
		last_activity_time = HAL_GetTick();
		CurrentState = STATE_NORMAL_RUN;

		HAL_Delay(200);	// debounce delay
		return;
	}
	//	wait for RTC alarm wakeup
	if(rtc_wakeup_flag == 1){
		rtc_wakeup_flag = 0;

		AppLogic_PerpiheralsPollingEnable();

		//	Read ADC value
		if (HAL_ADC_PollForConversion(&hadc1, 1000) == HAL_OK) {
			uint32_t adc_raw_value = HAL_ADC_GetValue(&hadc1);
		    hum_get_p(&sensor, adc_raw_value);

		    //	Check for watering
		    if (adc_raw_value > watering_point_get_raw(&sensor)) {
		    	AppLogic_PerpiheralsPollingDisable();
		    	AppLogic_PeripheralsINTEnable();

		    	LCD_Wakeup(&lcd_screen);
		    	LCD_Clear(&lcd_screen);
				CurrentState = STATE_WATERING;
				return;
			}
		}

		AppLogic_PerpiheralsPollingDisable();

		//	Set up RTC alarm for next sleep
		Set_RTC_Alarm_Seconds(15);
	}

	HAL_SuspendTick();
	HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);

	SystemClock_Config();
	HAL_ResumeTick();
}

/*
 * 	Happens when:	- Soil moisture percent value goes under watering point
 *
 * 	Enable watering procedure then go back to NORMAL_RUN
 */
static void AppLogic_WateringModeHandler(void){

	Watering_StartProcedure(&sensor, &lcd_screen);

	LCD_LoadHomeScreen(&lcd_screen);
	last_activity_time = HAL_GetTick();
	CurrentState = STATE_NORMAL_RUN;
}

/*
 * 	Happens when:	- Device in STATE_NORMAL_RUN & user holds settings button for 2 seconds
 *
 * 	Turns on settings menu & allows user to change device configuration, menu exit -> STATE_NORMAL_RUN
 */
static void AppLogic_SettingsMenuModeHandler(void){
	AppLogic_PeripheralsINTDisable();

	settings_menu(&sensor, &lcd_screen);

	//	Quit menu & update activity counter
	LCD_LoadHomeScreen(&lcd_screen);
	last_activity_time = HAL_GetTick();

	bme_read_flag = 0;
	adc_read_flag = 0;

	AppLogic_PeripheralsINTEnable();

	CurrentState = STATE_NORMAL_RUN;
}



/*
 * MAIN FUNCTIONS
 */


/*
 * Program initiazation function
 *
 * Start in NORMAL_RUN_STATE, configure peripherals to INT mode
 */
void AppLogic_Init(void) {
	//	Load user settings
	Load_From_Flash(&sensor);

	//	ADC initial config
	hadc1.Instance->HTR = watering_point_get_raw(&sensor);
	hadc1.Instance->LTR = 0;

	AppLogic_PeripheralsINTEnable();

	//	Set up LCD
	LCD_Init(&lcd_screen);

	LCD_LoadHomeScreen(&lcd_screen);
	//	Set up BME280
	bme_Init(&bme280);

    CurrentState = STATE_NORMAL_RUN;
    last_activity_time = HAL_GetTick();
}


/*
 * 	Main while loop operating modes
 */
void AppLogic_RunStateMachine(void) {
	  switch(CurrentState){

	  	  case STATE_NORMAL_RUN:
	  		AppLogic_NormalRunHandler();
			break;

	  	  case STATE_SLEEP:
	  		AppLogic_SleepModeHandler();
	  		break;

	  	  case STATE_WATERING:
	  		AppLogic_WateringModeHandler();
	  		break;

	  	  case STATE_SETTINGS_MENU:
	  		AppLogic_SettingsMenuModeHandler();
			break;
	  }
}

