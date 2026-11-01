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
/* Thread flags */
#define FLAG_BTN_WAKEUP    (1U << 0)
#define FLAG_BTN_SETTINGS  (1U << 1)
#define FLAG_BTN_DETAILS   (1U << 2)
#define FLAG_BTN_DATA      (1U << 3)
#define FLAG_WATERING      (1U << 4)
#define FLAG_BLE_SEND      (1U << 5)

// ---------------------------------------------- defines -----------------------------------------
/*	Device configuration constants */
#define INACTIVITY_TIME		20			//	Time in seconds that puts device to sleep after user inactivity
#define WATER_GOOD_LEVEL 	90			//	Soil moisture percentage value that satisfies device and stops watering
#define STABILIZATION_TIME	10			//	Time in seconds for water soaking after watering, delay
extern volatile uint8_t device_is_awake;
extern volatile uint8_t watering_active;

/* Task Handles */
#include "cmsis_os.h"
extern osMutexId_t i2c_mutex;
extern osThreadId_t SensorsTaskHandle;
extern osThreadId_t WateringTaskHandle;
extern osThreadId_t GUITaskHandle;
extern osThreadId_t BLETaskHandle;
extern const osThreadAttr_t BLETask_attributes;
extern void StartBLETask(void *argument);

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
