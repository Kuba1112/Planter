#ifndef PLANTER_TESTS_FFF_HAL_HPP_
#define PLANTER_TESTS_FFF_HAL_HPP_

#include <fff.h>
#include "cmsis_os.h"
#include "stm32f1xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

DECLARE_FAKE_VOID_FUNC(HAL_GPIO_Init, GPIO_TypeDef*, GPIO_InitTypeDef*);
DECLARE_FAKE_VOID_FUNC(HAL_GPIO_WritePin, GPIO_TypeDef*, uint16_t, GPIO_PinState);
DECLARE_FAKE_VALUE_FUNC(GPIO_PinState, HAL_GPIO_ReadPin, GPIO_TypeDef*, uint16_t);

DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_ConfigChannel, ADC_HandleTypeDef*, ADC_ChannelConfTypeDef*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_Start, ADC_HandleTypeDef*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_Stop, ADC_HandleTypeDef*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADCEx_Calibration_Start, ADC_HandleTypeDef*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_PollForConversion, ADC_HandleTypeDef*, uint32_t);
DECLARE_FAKE_VALUE_FUNC(uint32_t, HAL_ADC_GetValue, ADC_HandleTypeDef*);

DECLARE_FAKE_VOID_FUNC(HAL_DBGMCU_DisableDBGStopMode);
DECLARE_FAKE_VOID_FUNC(HAL_NVIC_ClearPendingIRQ, int);
DECLARE_FAKE_VOID_FUNC(HAL_SuspendTick);
DECLARE_FAKE_VOID_FUNC(HAL_ResumeTick);
DECLARE_FAKE_VOID_FUNC(HAL_PWR_EnterSTOPMode, uint32_t, uint8_t);
DECLARE_FAKE_VOID_FUNC(HAL_PWR_EnableBkUpAccess);
DECLARE_FAKE_VALUE_FUNC(uint32_t, HAL_RTCEx_BKUPRead, RTC_HandleTypeDef*, uint32_t);
DECLARE_FAKE_VOID_FUNC(HAL_RTCEx_BKUPWrite, RTC_HandleTypeDef*, uint32_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_Transmit_DMA, UART_HandleTypeDef*, const uint8_t*, uint16_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_Receive, UART_HandleTypeDef*, uint8_t*, uint16_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_Receive_IT, UART_HandleTypeDef*, uint8_t*, uint16_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_AbortReceive, UART_HandleTypeDef*);

DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Init, I2C_HandleTypeDef*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_DeInit, I2C_HandleTypeDef*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Master_Transmit, I2C_HandleTypeDef*, uint16_t, uint8_t*, uint16_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Master_Receive, I2C_HandleTypeDef*, uint16_t, uint8_t*, uint16_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Mem_Write, I2C_HandleTypeDef*, uint16_t, uint16_t, uint16_t, uint8_t*, uint16_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Mem_Read, I2C_HandleTypeDef*, uint16_t, uint16_t, uint16_t, uint8_t*, uint16_t, uint32_t);

DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_TIM_PWM_Start, TIM_HandleTypeDef*, uint32_t);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_TIM_PWM_Stop, TIM_HandleTypeDef*, uint32_t);

DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASH_Unlock);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASH_Lock);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASHEx_Erase, FLASH_EraseInitTypeDef*, uint32_t*);
DECLARE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASH_Program, uint32_t, uintptr_t, uint64_t);

DECLARE_FAKE_VALUE_FUNC(uint32_t, HAL_GetTick);
DECLARE_FAKE_VALUE_FUNC(osStatus_t, osDelay, uint32_t);
DECLARE_FAKE_VALUE_FUNC(osThreadId_t, osThreadGetId);
DECLARE_FAKE_VALUE_FUNC(uint32_t, osThreadFlagsSet, osThreadId_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(uint32_t, osThreadFlagsClear, uint32_t);
DECLARE_FAKE_VALUE_FUNC(uint32_t, osThreadFlagsWait, uint32_t, uint32_t, uint32_t);
DECLARE_FAKE_VALUE_FUNC(uint8_t, Safety_IsBrownoutActive);

#ifdef __cplusplus
}
#endif

namespace test_fakes {

/** @brief Reset every STM32 HAL and CMSIS-RTOS FFF fake to default HAL_OK / osOK state. */
void resetHalFakes();

} // namespace test_fakes

#endif /* PLANTER_TESTS_FFF_HAL_HPP_ */
