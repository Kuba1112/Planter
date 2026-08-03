// --------------------------------------------------- includes ---------------------------------------------------
#include "settings.h"

#include <stdio.h>
#include "main.h"
#include "helpers.h"
#include "plants.h"
#include <string.h>

// -------------------------------------------------------- variables ----------------------------------------------
extern ADC_HandleTypeDef hadc1;
#include "cmsis_os.h"

// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
 * ---------------STATIC FUNCTIONS -------------------
 * --------------------------------------------------- */

static void handle_callibration(sensor_handle_t *sensor, sh1106_handle_t *disp){

	// Temporarily disable Analog Watchdog to prevent watering during calibration
	uint32_t old_htr = hadc1.Instance->HTR;
	hadc1.Instance->HTR = 4095;

	//		GET MAX SENSOR READ
	SH1106_Clear(disp);
	SH1106_SetCursor(disp, 1,10);
	SH1106_PrintString(disp, "Please, take DRY");
	SH1106_SetCursor(disp, 2,10);
	SH1106_PrintString(disp, "sensor measurement");
	SH1106_SetCursor(disp, 4,10);
	SH1106_PrintString(disp, "Continue->O button");

	while(1){
		Sensors_PowerUp();
		HAL_ADC_Start(&hadc1);
		if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
			sensor->hum_raw = HAL_ADC_GetValue(&hadc1);
		}
		Sensors_PowerDown();

		osDelay(50);

		if(is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			sensor->calib_max = sensor->hum_raw;
			break;
		}
	}

	HAL_Delay(150);

	//		GET MIN SENSOR READ
	SH1106_Clear(disp);
	SH1106_SetCursor(disp, 1,10);
	SH1106_PrintString(disp, "Please, take WATERED");
	SH1106_SetCursor(disp, 2,10);
	SH1106_PrintString(disp, "sensor measurement");
	SH1106_SetCursor(disp, 4,10);
	SH1106_PrintString(disp, "Continue->O button");

	while(1){
		Sensors_PowerUp();
		HAL_ADC_Start(&hadc1);
		if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
			sensor->hum_raw = HAL_ADC_GetValue(&hadc1);
		}
		Sensors_PowerDown();

		osDelay(50);

		if(is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			sensor->calib_min = sensor->hum_raw;
			break;
		}
	}

	osDelay(150);

	//		CALLIBRATION FINISHED
	SH1106_Clear(disp);
	SH1106_SetCursor(disp,4,40);
	SH1106_PrintString(disp, "Callibration");
	SH1106_SetCursor(disp,5,40);
	SH1106_PrintString(disp, "complete!");
	osDelay(2000);

	// Restore Analog Watchdog
	hadc1.Instance->HTR = old_htr;
}

static void ask_callibration(sensor_handle_t *sensor, sh1106_handle_t *disp){
	SH1106_Clear(disp);
	SH1106_SetCursor(disp,1,2);
	SH1106_PrintString(disp, "Do you want to");
	SH1106_SetCursor(disp,2,2);
	SH1106_PrintString(disp, "begin callibration?");
	SH1106_SetCursor(disp,4,2);
	SH1106_PrintString(disp, "YES(UP) <-> NO(DOWN)");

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

/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */

void settings_menu(sensor_handle_t *sensor, sh1106_handle_t *disp){
	SH1106_Clear(disp);
	HAL_Delay(300);

	uint8_t in_menu = 1;
	uint8_t edit_mode = 0;			// 0 = navigation, 1 = edit value
	uint8_t selected_setting = 0;	// 0=callib, 1=wtr_point, 2=plant
	uint8_t calib_mode = 0;


	uint32_t last_lcd_refresh = 0;
	char lcd_buffer[32];

	SH1106_SetCursor(disp, 1, 2);
	SH1106_PrintString(disp, "Settings");

	while (in_menu) {
		//		100ms resfresh rate
		if(HAL_GetTick() - last_lcd_refresh >= 100){
			last_lcd_refresh = HAL_GetTick();

			char cursor_cal = ' ';
			char cursor_point = ' ';
			char cursor_plant = ' ';

			if(selected_setting == 0) cursor_cal = edit_mode ? '*' : '>';
			if(selected_setting == 1) cursor_point = edit_mode ? '*' : '>';
			if(selected_setting == 2) cursor_plant = edit_mode ? '*' : '>';

			//		Print callibration option
			snprintf(lcd_buffer, sizeof(lcd_buffer), "%c Callibration: %d", cursor_cal, calib_mode);
			SH1106_SetCursor(disp, 3, 2);
			SH1106_PrintString(disp, lcd_buffer);

			//		Print watering_point setting
			snprintf(lcd_buffer, sizeof(lcd_buffer), "%c Watering point:%3d%%", cursor_point, sensor->watering_point);
			SH1106_SetCursor(disp, 5, 2);
			SH1106_PrintString(disp, lcd_buffer);

			//		Print plant setting
			snprintf(lcd_buffer, sizeof(lcd_buffer), "%c Plant:%s", cursor_plant, plant_profiles[sensor->plant_index].name);
			// Pad with spaces to clear old text if name is shorter
			for(int i=strlen(lcd_buffer); i<21; i++) lcd_buffer[i] = ' ';
			lcd_buffer[21] = '\0';
			SH1106_SetCursor(disp, 7, 2);
			SH1106_PrintString(disp, lcd_buffer);

		}

		//		BUTTON_A Click
		if(HAL_GPIO_ReadPin(BUTTON_A_GPIO_Port, BUTTON_A_Pin) == GPIO_PIN_RESET){
			if(edit_mode == 1){
				if (selected_setting == 0) calib_mode = !calib_mode;
				if (selected_setting == 1 && sensor->watering_point < 50) sensor->watering_point++;
				if (selected_setting == 2 && sensor->plant_index < NUM_PLANT_PROFILES-1) sensor->plant_index++;
			} else{
				if(selected_setting > 0) selected_setting--;
			}
			osDelay(150);
		}

		//		BUTTON_B Click
		if(HAL_GPIO_ReadPin(BUTTON_B_GPIO_Port, BUTTON_B_Pin) == GPIO_PIN_RESET){
			if(edit_mode == 1){
				if (selected_setting == 0) calib_mode = !calib_mode;
				if (selected_setting == 1 && sensor->watering_point > 0) sensor->watering_point--;
				if (selected_setting == 2 && sensor->plant_index > 0) sensor->plant_index--;
			} else{
				if(selected_setting < 2) selected_setting++;
			}
			osDelay(150);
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

				__disable_irq();
				//	Update all to flash
				Save_To_Flash(sensor);
				__enable_irq();

				//	Update watering point for ADC Watchdog
				hadc1.Instance->HTR = watering_point_get_raw(sensor);

				//	Wait for button release
				while(HAL_GPIO_ReadPin(BUTTON_C_GPIO_Port, BUTTON_C_Pin) == GPIO_PIN_RESET);
				osDelay(50);

			} else if (press_duration > 30){	//	BUTTON CLICK = EDIT MODE ON/OFF
				edit_mode = !edit_mode;
				osDelay(150);
			}

		}

		//	Callibration handler
		if(calib_mode == 1){
			ask_callibration(sensor, disp);
			calib_mode = 0;
			SH1106_Clear(disp);
			SH1106_SetCursor(disp, 1, 10);
			SH1106_PrintString(disp, "Settings");
		}

	}

	SH1106_Clear(disp);
}

