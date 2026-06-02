/**
 * @file    settings.h
 * @brief   Module responsible for handling settings menu
 * @details User enters settings menu and can configure device pressing buttons
 *
 * 		BUTTON C -> OPEN/CLOSE MENU
 *  	BUTTON A -> UP
 *  	BUTTON B -> DOWN
 */
#ifndef SRC_SETTINGS_H_
#define SRC_SETTINGS_H_

// ---------------------------------------------- includes ----------------------------------------
#include "LCD_Lib.h"
#include "watering.h"
#include "main.h"
#include "helpers.h"

extern ADC_HandleTypeDef hadc1;

// ---------------------------------------------- defines -----------------------------------------

//		ALL AVAILABLE SETTINGS
enum settings{
	callibration = 0,
	set_watering_point = 1,
	set_watering_time = 2,
};

// ---------------------------------------------- functions ---------------------------------------
void settings_menu(sensor_handle_t *sensor, lcd_handle_t *disp);

#endif /* SRC_SETTINGS_H_ */
