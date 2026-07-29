// --------------------------------------------------- includes ---------------------------------------------------
#include "AppLogic.h"

#include "Lcd.h"
#include "air_sens.h"
#include "watering.h"
#include "settings.h"
#include "helpers.h"
#include "main.h"
#include "light_sens.h"

#include <stdio.h>

// -------------------------------------------------------- variables ----------------------------------------------
/* State init */
volatile SystemState_t CurrentState = STATE_NORMAL_RUN;
uint32_t last_activity_time = 0;

/* System flags */
volatile uint8_t sht_read_flag = 0;
volatile uint8_t user_wakeup_flag = 0;
volatile uint8_t adc_read_flag = 0;
volatile uint8_t rtc_wakeup_flag = 0;
volatile uint8_t user_settings_flag = 0;
volatile uint8_t user_details_flag = 0;
volatile uint8_t user_data_flag = 0;

// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
 * ---------------STATIC FUNCTIONS -------------------
 * --------------------------------------------------- */

/*
 * 	Happens when:	- Device Start, - User wakeup button press
 *
 * 	LCD on, 2 seconds data refresh rate - BME/SENS INT mode
 */
static void AppLogic_NormalRunHandler(void){
	//	Timer interrupt for SHT4x values read
	if (sht_read_flag == 1) {
		sht_read_flag = 0;
		AirSens_ReadValues();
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
	LCD_PrintTemp(&lcd_screen, sht4x.tempCx100, 2, 2);
	LCD_PrintAirHum(&lcd_screen, sht4x.air_hum, 3, 2);
	LCD_PrintHum(&lcd_screen, sensor.hum_p, 6, 2);
	HAL_Delay(50);

	//	Polling for 60 seconds no activity -> device sleep
	if (HAL_GetTick() - last_activity_time > INACTIVITY_TIME*1000){
		SH1106_Sleep(&lcd_screen);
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

	//	Check for data screen switch
	if(user_data_flag == 1){
		AppLogic_DataScreen(&sht4x, &lcd_screen);
		user_data_flag = 0;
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
		SH1106_Wakeup(&lcd_screen);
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

		    	SH1106_Wakeup(&lcd_screen);
		    	SH1106_Clear(&lcd_screen);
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

	sht_read_flag = 0;
	adc_read_flag = 0;

	AppLogic_PeripheralsINTEnable();

	CurrentState = STATE_NORMAL_RUN;
}


/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */

/*
 * Program initiazation function
 *
 * Start in NORMAL_RUN_STATE, configure peripherals to INT mode
 */
void AppLogic_Init(void) {
	//	Load user settings
	Load_From_Flash(&sensor);

//	sensor.calib_min = 1400;
//	sensor.calib_max = 4065;

	//	ADC initial config
	hadc1.Instance->HTR = watering_point_get_raw(&sensor);
	hadc1.Instance->LTR = 0;

	AppLogic_PeripheralsINTEnable();

	//	Set up LCD
	SH1106_Init(&lcd_screen);

	LCD_LoadHomeScreen(&lcd_screen);
	//	Set up BME280 (SHT4x)
	AirSens_Init();
	
	// Set up TSL25911
	LightSens_Init();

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
