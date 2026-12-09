/**
 * @file app_bridge.h
 * @brief C-compatible entry points bridging STM32CubeMX (C) to @ref app::App (C++).
 */

#ifndef PLANTER_APP_BRIDGE_H_
#define PLANTER_APP_BRIDGE_H_

#include <stdint.h>
#include "cmsis_os.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Early pre-RTOS hardware setup (call from main() before osKernelInitialize). */
void App_EarlyInit(void);

/** @brief Initialize RTOS mutexes and register thread handles created in main(). */
void App_InitRtos(osThreadId_t gui_thread,
                  osThreadId_t watering_thread,
                  osThreadId_t ble_thread);

/** @brief RTOS task entry points called by CMSIS-RTOS v2. */
void StartInitTask(void *argument);
void StartSensorsTask(void *argument);
void StartWateringTask(void *argument);
void StartGUITask(void *argument);
void StartBLETask(void *argument);

/** @brief ISR-safe EXTI button callback. */
void App_OnButtonIrq(uint16_t gpio_pin);

/** @brief ISR-safe ADC analog watchdog callback. */
void App_OnAdcWatchdogIrq(void);

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_APP_BRIDGE_H_ */
