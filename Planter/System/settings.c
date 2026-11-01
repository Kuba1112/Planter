// --------------------------------------------------- includes ---------------------------------------------------
#include "settings.h"

#include <stdio.h>
#include "main.h"
#include "helpers.h"
#include "plants.h"
#include "AppLogic.h"
#include <string.h>

// Calibration needs the user to move the sensor between dry and wet soil, so it gets
// a longer inactivity limit than the menus (INACTIVITY_TIME). Seconds.
#define CALIB_TIMEOUT_S		120

// -------------------------------------------------------- variables ----------------------------------------------
extern ADC_HandleTypeDef hadc1;
#include "cmsis_os.h"

// -------------------------------------------------------- functions ----------------------------------------------

/* ---------------------------------------------------
 * ---------------STATIC FUNCTIONS -------------------
 * --------------------------------------------------- */

/*
 * Returns 1 if calibration was aborted because of inactivity (CALIB_TIMEOUT_S per step),
 * in which case the previous calibration values are restored.
 */
static uint8_t handle_callibration(sensor_handle_t *sensor, sh1106_handle_t *disp){

	// Temporarily disable Analog Watchdog to prevent watering during calibration
	uint32_t old_htr = hadc1.Instance->HTR;
	hadc1.Instance->HTR = 4095;

	uint16_t old_calib_min = sensor->calib_min;
	uint16_t old_calib_max = sensor->calib_max;
	uint32_t step_start = HAL_GetTick();

	char raw_str[24];

	//		GET MAX SENSOR READ (DRY SOIL / AIR)
	SH1106_Clear(disp);
	SH1106_SetCursor(disp, 1, 10);
	SH1106_PrintString(disp, "Please, take DRY");
	SH1106_SetCursor(disp, 2, 10);
	SH1106_PrintString(disp, "sensor measurement");
	SH1106_SetCursor(disp, 6, 10);
	SH1106_PrintString(disp, "Save -> O button");

	while(1){
		if ((HAL_GetTick() - step_start) > (CALIB_TIMEOUT_S * 1000)) {
			goto aborted;
		}

		sensor->hum_raw = SoilSens_ReadRawFiltered();

		snprintf(raw_str, sizeof(raw_str), "Raw: %4u   ", sensor->hum_raw);
		SH1106_SetCursor(disp, 4, 10);
		SH1106_PrintString(disp, raw_str);

		osDelay(80);

		if(is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			sensor->calib_max = sensor->hum_raw;
			break;
		}
	}

	osDelay(200);
	step_start = HAL_GetTick();

	//		GET MIN SENSOR READ (WATERED SOIL / WATER)
	SH1106_Clear(disp);
	SH1106_SetCursor(disp, 1, 10);
	SH1106_PrintString(disp, "Please, take WET");
	SH1106_SetCursor(disp, 2, 10);
	SH1106_PrintString(disp, "sensor measurement");
	SH1106_SetCursor(disp, 6, 10);
	SH1106_PrintString(disp, "Save -> O button");

	while(1){
		if ((HAL_GetTick() - step_start) > (CALIB_TIMEOUT_S * 1000)) {
			goto aborted;
		}

		sensor->hum_raw = SoilSens_ReadRawFiltered();

		snprintf(raw_str, sizeof(raw_str), "Raw: %4u   ", sensor->hum_raw);
		SH1106_SetCursor(disp, 4, 10);
		SH1106_PrintString(disp, raw_str);

		osDelay(80);

		if(is_button_clicked(BUTTON_C_GPIO_Port, BUTTON_C_Pin)){
			sensor->calib_min = sensor->hum_raw;
			break;
		}
	}

	osDelay(200);

	// Validation: DRY (calib_max) must be significantly higher than WET (calib_min)
	if (sensor->calib_max <= sensor->calib_min + 100) {
		if (sensor->calib_min > sensor->calib_max + 100) {
			uint16_t tmp = sensor->calib_max;
			sensor->calib_max = sensor->calib_min;
			sensor->calib_min = tmp;
		} else {
			sensor->calib_min = 1400;
			sensor->calib_max = 4065;
		}
	}

	//		CALLIBRATION FINISHED
	SH1106_Clear(disp);
	SH1106_SetCursor(disp, 4, 40);
	SH1106_PrintString(disp, "Callibration");
	SH1106_SetCursor(disp, 5, 40);
	SH1106_PrintString(disp, "complete!");
	osDelay(2000);

	// Restore Analog Watchdog
	hadc1.Instance->HTR = old_htr;
	return 0;

aborted:
	// Nobody finished the calibration: keep the previous values
	sensor->calib_min = old_calib_min;
	sensor->calib_max = old_calib_max;
	hadc1.Instance->HTR = old_htr;

	SH1106_Clear(disp);
	SH1106_SetCursor(disp, 4, 40);
	SH1106_PrintString(disp, "Callibration");
	SH1106_SetCursor(disp, 5, 40);
	SH1106_PrintString(disp, "cancelled");
	osDelay(2000);
	return 1;
}

/*
 * Returns 1 if the question or the calibration itself was left because of inactivity.
 * No answer within INACTIVITY_TIME counts as NO.
 */
static uint8_t ask_callibration(sensor_handle_t *sensor, sh1106_handle_t *disp){
	SH1106_Clear(disp);
	SH1106_SetCursor(disp,1,2);
	SH1106_PrintString(disp, "Do you want to");
	SH1106_SetCursor(disp,2,2);
	SH1106_PrintString(disp, "begin callibration?");
	SH1106_SetCursor(disp,4,2);
	SH1106_PrintString(disp, "YES(UP) <-> NO(DOWN)");

	uint32_t asked_at = HAL_GetTick();
	while(1){
		if ((HAL_GetTick() - asked_at) > (INACTIVITY_TIME * 1000)) {
			return 1;
		}

		if(is_button_clicked(BUTTON_A_GPIO_Port, BUTTON_A_Pin)){
			return handle_callibration(sensor,disp);
		}

		if(is_button_clicked(BUTTON_B_GPIO_Port, BUTTON_B_Pin)){
			return 0;
		}

		osDelay(50);	// do not starve lower-priority tasks while waiting
	}
}

/*
 * Persist settings and apply the new watering point to the ADC watchdog.
 * Used both for the normal exit (BUTTON_C hold) and for the inactivity exit,
 * because menu edits are applied to *sensor live and must not be left half-saved.
 */
static void save_settings(sensor_handle_t *sensor){
	__disable_irq();
	Save_To_Flash(sensor);
	__enable_irq();

	hadc1.Instance->HTR = watering_point_get_raw(sensor);
}

/* ---------------------------------------------------
 * ---------------PUBLIC FUNCTIONS -------------------
 * --------------------------------------------------- */

/*
 * Returns 1 if the menu was left because of user inactivity (INACTIVITY_TIME since the
 * last button press; settings are saved like on a normal exit), 0 on BUTTON_C hold.
 */
uint8_t settings_menu(sensor_handle_t *sensor, sh1106_handle_t *disp){
	SH1106_Clear(disp);
	HAL_Delay(300);

	uint8_t in_menu = 1;
	uint8_t edit_mode = 0;			// 0 = navigation, 1 = edit value
	uint8_t selected_setting = 0;	// 0=callib, 1=wtr_point, 2=plant
	uint8_t calib_mode = 0;


	uint32_t last_lcd_refresh = 0;
	uint32_t last_input = HAL_GetTick();
	uint8_t timed_out = 0;
	char lcd_buffer[32];

	SH1106_SetCursor(disp, 1, 2);
	SH1106_PrintString(disp, "Settings");

	while (in_menu) {
		//		Leave on inactivity so the menu cannot keep the device from sleeping
		if ((HAL_GetTick() - last_input) > (INACTIVITY_TIME * 1000)) {
			save_settings(sensor);
			timed_out = 1;
			break;
		}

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
			last_input = HAL_GetTick();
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
			last_input = HAL_GetTick();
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
			last_input = HAL_GetTick();

			if (press_duration >= 1000) {		//	BUTTON HOLD = EXIT
				in_menu = 0;

				//	Update all to flash + watering point for ADC Watchdog
				save_settings(sensor);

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
			uint8_t calib_timed_out = ask_callibration(sensor, disp);
			calib_mode = 0;
			if (calib_timed_out) {
				save_settings(sensor);
				timed_out = 1;
				break;
			}
			last_input = HAL_GetTick();
			SH1106_Clear(disp);
			SH1106_SetCursor(disp, 1, 10);
			SH1106_PrintString(disp, "Settings");
		}

	}

	SH1106_Clear(disp);
	return timed_out;
}

