/*
 * callibration.c
 *
 *  Created on: Apr 23, 2026
 *      Author: kubal
 */

#include "callibration.h"

#include <stdio.h>

void handle_callibration(sensor_handle_t *sensor, lcd_handle_t *disp){

	//		GET MAX SENSOR READ
	LCD_Clear(disp);
	LCD_SetCursor(disp, 1,10);
	LCD_PrintString(disp, "Please, take DRY");
	LCD_SetCursor(disp, 2,10);
	LCD_PrintString(disp, "sensor measurement");
	LCD_SetCursor(disp, 4,10);
	LCD_PrintString(disp, "Continue->O button");

	while(1){
		if(is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			sensor->calib_max = sensor->hum_raw;
			break;
		}
	}

	HAL_Delay(150);

	//		GET MIN SENSOR READ
	LCD_Clear(disp);
	LCD_SetCursor(disp, 1,10);
	LCD_PrintString(disp, "Please, take WATERED");
	LCD_SetCursor(disp, 2,10);
	LCD_PrintString(disp, "sensor measurement");
	LCD_SetCursor(disp, 4,10);
	LCD_PrintString(disp, "Continue->O button");

	while(1){
		if(is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			sensor->calib_min = sensor->hum_raw;
			break;
		}
	}

	HAL_Delay(150);

	//		CALLIBRATION FINISHED
	LCD_Clear(disp);
	LCD_SetCursor(disp,4,40);
	LCD_PrintString(disp, "Callibration");
	LCD_SetCursor(disp,5,40);
	LCD_PrintString(disp, "complete!");
	HAL_Delay(2000);
}

void ask_callibration(sensor_handle_t *sensor, lcd_handle_t *disp){
	LCD_Clear(disp);
	LCD_SetCursor(disp,1,2);
	LCD_PrintString(disp, "Do you want to");
	LCD_SetCursor(disp,2,2);
	LCD_PrintString(disp, "begin callibration?");
	LCD_SetCursor(disp,4,2);
	LCD_PrintString(disp, "YES(UP) <-> NO(DOWN)");

	while(1){
		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin)){
			handle_callibration(sensor,disp);
			break;
		}

		if(is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin)){
			break;
		}
	}


}

