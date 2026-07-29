/**
 * @file    AppLogic.h
 * @brief   Device logic implementation module
 * @details Implementation of device state machine with its handler functions.
 *
 *
 */
#ifndef INC_APPLOGIC_H_
#define INC_APPLOGIC_H_

// ---------------------------------------------- includes ----------------------------------------
#include <stdint.h>

// ---------------------------------------------- types -------------------------------------------
/* Device state machine */
typedef enum{
	STATE_NORMAL_RUN,
	STATE_SLEEP,
	STATE_WATERING,
	STATE_SETTINGS_MENU
} SystemState_t;

// ---------------------------------------------- defines -----------------------------------------
/*	Device configuration constants */
#define INACTIVITY_TIME		20			//	Time in seconds that puts device to sleep after user inactivity
#define WATER_GOOD_LEVEL 	90			//	Soil moisture percentage value that satisfies device and stops watering
#define STABILIZATION_TIME	10			//	Time in seconds for water soaking after watering, delay

// ---------------------------------------------- variables ---------------------------------------
extern volatile SystemState_t CurrentState;

extern volatile uint8_t rtc_wakeup_flag;
extern volatile uint8_t sht_read_flag;
extern volatile uint8_t adc_read_flag;
extern volatile uint8_t user_wakeup_flag;
extern volatile uint8_t user_settings_flag;
extern volatile uint8_t user_details_flag;
extern volatile uint8_t user_data_flag;

extern uint32_t last_activity_time;

// ---------------------------------------------- functions ---------------------------------------
/*	Main init & loop functions */

/**
 * @brief	Function initializing device when turned on
 */
void AppLogic_Init(void);

/**
 * @brief	Device state machine running in main superloop
 */
void AppLogic_RunStateMachine(void);

#endif /* INC_APPLOGIC_H_ */
