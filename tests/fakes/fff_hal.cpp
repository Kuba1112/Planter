#include "fakes/fff_hal.hpp"

extern "C" {

DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_ConfigChannel, ADC_HandleTypeDef*, ADC_ChannelConfTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_Start, ADC_HandleTypeDef*);
DEFINE_FAKE_VALUE_FUNC(HAL_StatusTypeDef, HAL_ADC_PollForConversion, ADC_HandleTypeDef*, uint32_t);
DEFINE_FAKE_VALUE_FUNC(uint32_t, HAL_ADC_GetValue, ADC_HandleTypeDef*);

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

} // extern "C"

namespace test_fakes {

void resetHalFakes() {
    RESET_FAKE(HAL_ADC_ConfigChannel);
    RESET_FAKE(HAL_ADC_Start);
    RESET_FAKE(HAL_ADC_PollForConversion);
    RESET_FAKE(HAL_ADC_GetValue);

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
    FFF_RESET_HISTORY();

    HAL_ADC_ConfigChannel_fake.return_val = HAL_OK;
    HAL_ADC_Start_fake.return_val = HAL_OK;
    HAL_ADC_PollForConversion_fake.return_val = HAL_OK;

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

    osDelay_fake.return_val = osOK;
}

} // namespace test_fakes
