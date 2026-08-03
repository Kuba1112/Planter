// --------------------------------------------------- includes ---------------------------------------------------
#include "AppLogic.h"

#include "Lcd.h"
#include "air_sens.h"
#include "watering.h"
#include "settings.h"
#include "helpers.h"
#include "main.h"
#include "light_sens.h"
#include "cmsis_os.h"

#include <stdio.h>

// -------------------------------------------------------- variables ----------------------------------------------
volatile uint8_t device_is_awake = 0;
volatile uint8_t watering_active = 0;

// -------------------------------------------------------- functions ----------------------------------------------

/*
 * Program initiazation function
 */
void AppLogic_Init(void) {
	// Optional early init before RTOS starts (most is moved to StartInitTask)
}

void StartInitTask(void *argument){
	//	Load user settings
	Load_From_Flash(&sensor);

	//	ADC initial config
	hadc1.Instance->HTR = watering_point_get_raw(&sensor);
	hadc1.Instance->LTR = 0;
    
    // Set up LCD
	SH1106_Init(&lcd_screen);
	LCD_LoadHomeScreen(&lcd_screen);
    
    // Set up Sensors
	AirSens_Init();
	LightSens_Init();
	//	Enable Peripherals
	Sensors_PowerUp();

	device_is_awake = 1;
	osThreadExit();
}