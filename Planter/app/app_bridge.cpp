/**
 * @file app_bridge.cpp
 * @brief C-to-C++ bridge instantiating the single static @ref app::App root object.
 */

#include "app_bridge.h"
#include "app.hpp"
#include "main.h"

extern "C" {
extern I2C_HandleTypeDef hi2c1;
extern ADC_HandleTypeDef hadc1;
extern RTC_HandleTypeDef hrtc;
extern TIM_HandleTypeDef htim2;
extern UART_HandleTypeDef huart1;
}

namespace {
app::App s_app(&hi2c1, &hadc1, &hrtc, &htim2, &huart1);
} // namespace

extern "C" {

void App_EarlyInit(void) {
    s_app.earlyInit();
}

void App_InitRtos(osThreadId_t gui_thread,
                  osThreadId_t watering_thread,
                  osThreadId_t ble_thread) {
    s_app.initRtos(gui_thread, watering_thread, ble_thread);
}

void StartSensorsTask(void *argument) {
    (void)argument;
    s_app.runSensorsTask();
}

void StartWateringTask(void *argument) {
    (void)argument;
    s_app.runWateringTask();
}

void StartGUITask(void *argument) {
    (void)argument;
    s_app.runGuiTask();
}

void StartBLETask(void *argument) {
    (void)argument;
    s_app.runBleTask();
}

void App_OnButtonIrq(uint16_t gpio_pin) {
    s_app.onButtonIrq(gpio_pin);
}

void App_OnAdcWatchdogIrq(void) {
    s_app.onAdcWatchdogIrq();
}

void HAL_RTC_AlarmAEventCallback(RTC_HandleTypeDef *rtc) {
    (void)rtc;
    bsp::PowerControl::handleRtcAlarmIrq();
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart == &huart1) {
        s_app.onUartRxComplete();
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart == &huart1) {
        s_app.onUartError();
    }
}

} // extern "C"
