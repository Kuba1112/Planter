/*
 * settings.c
 *
 *  Created on: Apr 13, 2026
 *      Author: kubal
 */
#include "settings.h"

#include <stdio.h>

extern ADC_HandleTypeDef hadc1;

//		ALL AVAILABLE SETTINGS

enum settings{
	callibration = 0,
	set_watering_point = 1,
	set_watering_time = 2,
};

//		BUTTON C -> OPEN/CLOSE MENU
//		BUTTON A -> UP
//		BUTTON B -> DOWN

void settings_menu(sensor_handle_t *sensor, lcd_handle_t *disp){
	LCD_Clear(disp);
	HAL_Delay(300);

	uint8_t in_menu = 1;
	uint8_t edit_mode = 0;			// 0 = navigation, 1 = edit value
	uint8_t selected_setting = 0;
	uint8_t calib_mode = 0;


	uint32_t last_lcd_refresh = 0;
	char lcd_buffer[32];

	LCD_SetCursor(disp, 1, 2);
	LCD_PrintString(disp, "Settings");

	while (in_menu) {
		//		100ms resfresh rate
		if(HAL_GetTick() - last_lcd_refresh >= 100){
			last_lcd_refresh = HAL_GetTick();

			char cursor_cal = ' ';
			char cursor_point = ' ';
			char cursor_time = ' ';

			if(selected_setting == callibration) cursor_cal = edit_mode ? '*' : '>';
			if(selected_setting == set_watering_point) cursor_point = edit_mode ? '*' : '>';	// if edit_mode = 1 -> cursor * (edit value), edit_mode = 0 -> cursor >(navigation)
			if(selected_setting == set_watering_time) cursor_time = edit_mode ? '*' : '>';

			//		Print callibration option
			snprintf(lcd_buffer, sizeof(lcd_buffer), "%c Callibration: %d", cursor_cal, calib_mode);
			LCD_SetCursor(disp, 3, 2);
			LCD_PrintString(disp, lcd_buffer);

			//		Print watering_point setting
			snprintf(lcd_buffer, sizeof(lcd_buffer), "%c Watering point:%3d%%", cursor_point, sensor->watering_point);
			LCD_SetCursor(disp, 5, 2);
			LCD_PrintString(disp, lcd_buffer);

			//		Print watering_time setting
			snprintf(lcd_buffer, sizeof(lcd_buffer), "%c Watering time:%3ds", cursor_time, sensor->watering_time);
			LCD_SetCursor(disp, 7, 2);
			LCD_PrintString(disp, lcd_buffer);


		}

		//		BUTTON_A Click
		if(HAL_GPIO_ReadPin(BUTTON_A_GPIO_Port, BUTTON_A_Pin) == GPIO_PIN_RESET){
			if(edit_mode == 1){
				if (selected_setting == callibration) calib_mode = !calib_mode;
				if (selected_setting == set_watering_point && sensor->watering_point < 50) sensor->watering_point++;
				if (selected_setting == set_watering_time && sensor->watering_time < 5) sensor->watering_time++;
			} else{
				if(selected_setting > 0) selected_setting--;
			}
			HAL_Delay(150);
		}

		//		BUTTON_B Click
		if(HAL_GPIO_ReadPin(BUTTON_B_GPIO_Port, BUTTON_B_Pin) == GPIO_PIN_RESET){
			if(edit_mode == 1){
				if (selected_setting == callibration) calib_mode = !calib_mode;
				if (selected_setting == set_watering_point && sensor->watering_point > 0) sensor->watering_point--;
				if (selected_setting == set_watering_time && sensor->watering_time > 0) sensor->watering_time--;
			} else{
				if(selected_setting < 2) selected_setting++;
			}
			HAL_Delay(150);
		}

		//		BUTTON_C Click/Press
		if (HAL_GPIO_ReadPin(BUTTON_C_GPIO_Port, BUTTON_C_Pin) == GPIO_PIN_RESET) {
			uint32_t press_start = HAL_GetTick();

			while(HAL_GPIO_ReadPin(BUTTON_C_GPIO_Port, BUTTON_C_Pin) == GPIO_PIN_RESET) {
				if (HAL_GetTick() - press_start > 2000) {
					break;
				}
			}

			uint32_t press_duration = HAL_GetTick() - press_start;

			if (press_duration >= 1000) {		//	BUTTON HOLD = EXIT
				in_menu = 0;

				//	Update all to flash
				Save_To_Flash(sensor);

				//	Update watering point for ADC Watchdog
				hadc1.Instance->HTR = watering_point_get_raw(sensor);

				//	Wait for button release
				while(HAL_GPIO_ReadPin(BUTTON_C_GPIO_Port, BUTTON_C_Pin) == GPIO_PIN_RESET);
				HAL_Delay(50);

			} else if (press_duration > 30){	//	BUTTON CLICK = EDIT MODE ON/OFF
				edit_mode = !edit_mode;
				HAL_Delay(150);
			}

		}

		//	Callibration handler
		if(calib_mode == 1){
			ask_callibration(sensor, disp);
			calib_mode = 0;
			LCD_Clear(disp);
			LCD_SetCursor(disp, 1, 10);
			LCD_PrintString(disp, "Settings");
		}

	}

	LCD_Clear(disp);
}
