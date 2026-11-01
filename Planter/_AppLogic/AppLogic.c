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
#include "../BLE/ble_bthome.h"

#include <stdio.h>

// -------------------------------------------------------- variables ----------------------------------------------
volatile uint8_t device_is_awake = 1;
volatile uint8_t watering_active = 0;
osMutexId_t i2c_mutex = NULL;

// -------------------------------------------------------- functions ----------------------------------------------

/*
 * Program initiazation function
 */
void AppLogic_Init(void) {
	// Optional early init before RTOS starts (most is moved to StartInitTask)
	HAL_DBGMCU_DisableDBGStopMode();
    
    // Enable clocks for ports C and D
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    
    // Set unused PC and PD pins to Analog to prevent floating input leakage (saves ~300uA)
    // Since HSI and LSI are used, PD0/PD1 and PC14/PC15 are not used for crystals and are floating.
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    
    GPIO_InitStruct.Pin = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
    
    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);
}

void StartInitTask(void *argument){
    // Short delay to let power supply rails and display stabilize after power-on
    osDelay(50);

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
	BLE_Init();
	//	Enable Peripherals
	Sensors_PowerUp();

	device_is_awake = 1;
	osThreadExit();
}