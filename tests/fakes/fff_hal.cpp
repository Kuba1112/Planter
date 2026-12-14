#include "fakes/fff_hal.hpp"

extern "C" {

GPIO_TypeDef g_stub_gpioa{};
GPIO_TypeDef g_stub_gpiob{};
GPIO_TypeDef g_stub_gpioc{};
GPIO_TypeDef g_stub_gpiod{};
RTC_TypeDef g_stub_rtc{};
SysTick_Type g_stub_systick{};
PWR_TypeDef g_stub_pwr{};

DEFINE_FAKE_VOID_FUNC(HAL_GPIO_Init, GPIO_TypeDef*, GPIO_InitTypeDef*);
DEFINE_FAKE_VOID_FUNC(HAL_GPIO_WritePin, GPIO_TypeDef*, uint16_t, GPIO_PinState);
DEFINE_FAKE_VALUE_FUNC(GPIO_PinState, HAL_GPIO_ReadPin, GPIO_TypeDef*, uint16_t);

DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_ConfigChannel, ADC_HandleTypeDef*, ADC_ChannelConfTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_Start, ADC_HandleTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_Stop, ADC_HandleTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADCEx_Calibration_Start, ADC_HandleTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_PollForConversion, ADC_HandleTypeDef*, uint32_t);
DEFINE_FAKE_VALUE_FUNC(uint32_t, HAL_ADC_GetValue, ADC_HandleTypeDef*);

DEFINE_FAKE_VOID_FUNC(HAL_DBGMCU_DisableDBGStopMode);
DEFINE_FAKE_VOID_FUNC(HAL_NVIC_ClearPendingIRQ, int);
DEFINE_FAKE_VOID_FUNC(HAL_SuspendTick);
DEFINE_FAKE_VOID_FUNC(HAL_ResumeTick);
DEFINE_FAKE_VOID_FUNC(HAL_PWR_EnterSTOPMode, uint32_t, uint8_t);
DEFINE_FAKE_VOID_FUNC(HAL_PWR_EnableBkUpAccess);
DEFINE_FAKE_VALUE_FUNC(uint32_t, HAL_RTCEx_BKUPRead, RTC_HandleTypeDef*, uint32_t);
DEFINE_FAKE_VOID_FUNC(HAL_RTCEx_BKUPWrite, RTC_HandleTypeDef*, uint32_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_Transmit_DMA, UART_HandleTypeDef*, const uint8_t*, uint16_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_Receive, UART_HandleTypeDef*, uint8_t*, uint16_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_Receive_IT, UART_HandleTypeDef*, uint8_t*, uint16_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_UART_AbortReceive, UART_HandleTypeDef*);

DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Init, I2C_HandleTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_DeInit, I2C_HandleTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Master_Transmit, I2C_HandleTypeDef*, uint16_t, uint8_t*, uint16_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Master_Receive, I2C_HandleTypeDef*, uint16_t, uint8_t*, uint16_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Mem_Write, I2C_HandleTypeDef*, uint16_t, uint16_t, uint16_t, uint8_t*, uint16_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_I2C_Mem_Read, I2C_HandleTypeDef*, uint16_t, uint16_t, uint16_t, uint8_t*, uint16_t, uint32_t);

DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_TIM_PWM_Start, TIM_HandleTypeDef*, uint32_t);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_TIM_PWM_Stop, TIM_HandleTypeDef*, uint32_t);

DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASH_Unlock);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASH_Lock);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASHEx_Erase, FLASH_EraseInitTypeDef*, uint32_t*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_FLASH_Program, uint32_t, uintptr_t, uint64_t);

DEFINE_FAKE_VALUE_FUNC(uint32_t, HAL_GetTick);
DEFINE_FAKE_VALUE_FUNC(osStatus_t, osDelay, uint32_t);
DEFINE_FAKE_VALUE_FUNC(osThreadId_t, osThreadGetId);
DEFINE_FAKE_VALUE_FUNC(uint32_t, osThreadFlagsSet, osThreadId_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(uint32_t, osThreadFlagsClear, uint32_t);
DEFINE_FAKE_VALUE_FUNC(uint32_t, osThreadFlagsWait, uint32_t, uint32_t, uint32_t);
DEFINE_FAKE_VALUE_FUNC(uint8_t, Safety_IsBrownoutActive);

} // extern "C"

namespace test_fakes {

void resetHalFakes() {
    g_stub_gpioa = GPIO_TypeDef{};
    g_stub_gpiob = GPIO_TypeDef{};
    g_stub_gpioc = GPIO_TypeDef{};
    g_stub_gpiod = GPIO_TypeDef{};
    g_stub_rtc = RTC_TypeDef{};
    g_stub_rtc.CRL = RTC_CRL_RSF | RTC_CRL_RTOFF;
    g_stub_systick = SysTick_Type{};
    g_stub_systick.CTRL = SysTick_CTRL_TICKINT_Msk;
    g_stub_pwr = PWR_TypeDef{};
    g_stub_pwr.CR = PWR_CR_PVDE;

    RESET_FAKE(HAL_GPIO_Init);
    RESET_FAKE(HAL_GPIO_WritePin);
    RESET_FAKE(HAL_GPIO_ReadPin);

    RESET_FAKE(HAL_ADC_ConfigChannel);
    RESET_FAKE(HAL_ADC_Start);
    RESET_FAKE(HAL_ADC_Stop);
    RESET_FAKE(HAL_ADCEx_Calibration_Start);
    RESET_FAKE(HAL_ADC_PollForConversion);
    RESET_FAKE(HAL_ADC_GetValue);

    RESET_FAKE(HAL_DBGMCU_DisableDBGStopMode);
    RESET_FAKE(HAL_NVIC_ClearPendingIRQ);
    RESET_FAKE(HAL_SuspendTick);
    RESET_FAKE(HAL_ResumeTick);
    RESET_FAKE(HAL_PWR_EnterSTOPMode);
    RESET_FAKE(HAL_PWR_EnableBkUpAccess);
    RESET_FAKE(HAL_RTCEx_BKUPRead);
    RESET_FAKE(HAL_RTCEx_BKUPWrite);
    RESET_FAKE(HAL_UART_Transmit_DMA);
    RESET_FAKE(HAL_UART_Receive);
    RESET_FAKE(HAL_UART_Receive_IT);
    RESET_FAKE(HAL_UART_AbortReceive);

    RESET_FAKE(HAL_I2C_Init);
    RESET_FAKE(HAL_I2C_DeInit);
    RESET_FAKE(HAL_I2C_Master_Transmit);
    RESET_FAKE(HAL_I2C_Master_Receive);
    RESET_FAKE(HAL_I2C_Mem_Write);
    RESET_FAKE(HAL_I2C_Mem_Read);

    RESET_FAKE(HAL_TIM_PWM_Start);
    RESET_FAKE(HAL_TIM_PWM_Stop);

    RESET_FAKE(HAL_FLASH_Unlock);
    RESET_FAKE(HAL_FLASH_Lock);
    RESET_FAKE(HAL_FLASHEx_Erase);
    RESET_FAKE(HAL_FLASH_Program);

    RESET_FAKE(HAL_GetTick);
    RESET_FAKE(osDelay);
    RESET_FAKE(osThreadGetId);
    RESET_FAKE(osThreadFlagsSet);
    RESET_FAKE(osThreadFlagsClear);
    RESET_FAKE(osThreadFlagsWait);
    RESET_FAKE(Safety_IsBrownoutActive);
    FFF_RESET_HISTORY();

    HAL_ADC_ConfigChannel_fake.return_val = HAL_OK;
    HAL_ADC_Start_fake.return_val = HAL_OK;
    HAL_ADC_Stop_fake.return_val = HAL_OK;
    HAL_ADCEx_Calibration_Start_fake.return_val = HAL_OK;
    HAL_ADC_PollForConversion_fake.return_val = HAL_OK;

    HAL_GPIO_ReadPin_fake.return_val = GPIO_PIN_SET;

    HAL_I2C_Init_fake.return_val = HAL_OK;
    HAL_I2C_DeInit_fake.return_val = HAL_OK;
    HAL_I2C_Master_Transmit_fake.return_val = HAL_OK;
    HAL_I2C_Master_Receive_fake.return_val = HAL_OK;
    HAL_I2C_Mem_Write_fake.return_val = HAL_OK;
    HAL_I2C_Mem_Read_fake.return_val = HAL_OK;

    HAL_TIM_PWM_Start_fake.return_val = HAL_OK;
    HAL_TIM_PWM_Stop_fake.return_val = HAL_OK;

    HAL_FLASH_Unlock_fake.return_val = HAL_OK;
    HAL_FLASH_Lock_fake.return_val = HAL_OK;
    HAL_FLASHEx_Erase_fake.return_val = HAL_OK;
    HAL_FLASH_Program_fake.return_val = HAL_OK;
    HAL_UART_Transmit_DMA_fake.return_val = HAL_OK;
    HAL_UART_Receive_fake.return_val = HAL_OK;
    HAL_UART_Receive_IT_fake.return_val = HAL_OK;
    HAL_UART_AbortReceive_fake.return_val = HAL_OK;

    osDelay_fake.return_val = osOK;
    osThreadGetId_fake.return_val = nullptr;
    Safety_IsBrownoutActive_fake.return_val = 0u;
}

} // namespace test_fakes
