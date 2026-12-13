#ifndef PLANTER_TESTS_STUBS_STM32F1XX_HAL_H_
#define PLANTER_TESTS_STUBS_STM32F1XX_HAL_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HAL_OK      = 0x00u,
    HAL_ERROR   = 0x01u,
    HAL_BUSY    = 0x02u,
    HAL_TIMEOUT = 0x03u
} HAL_StatusTypeDef;

/* ---------- ADC stubs ---------- */
typedef struct {
    volatile uint32_t HTR;
    volatile uint32_t LTR;
} ADC_TypeDef;

typedef struct {
    ADC_TypeDef* Instance;
} ADC_HandleTypeDef;

typedef struct {
    uint32_t Channel;
    uint32_t Rank;
    uint32_t SamplingTime;
} ADC_ChannelConfTypeDef;

#define ADC_CHANNEL_2             2u
#define ADC_CHANNEL_7             7u
#define ADC_CHANNEL_VREFINT       17u
#define ADC_REGULAR_RANK_1        1u
#define ADC_SAMPLETIME_41CYCLES_5 4u
#define ADC_SAMPLETIME_239CYCLES_5 7u

HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef* hadc, ADC_ChannelConfTypeDef* sConfig);
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef* hadc);
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef* hadc, uint32_t Timeout);
uint32_t          HAL_ADC_GetValue(ADC_HandleTypeDef* hadc);

/* ---------- I2C stubs ---------- */
typedef struct {
    volatile uint32_t CR1;
} I2C_TypeDef;

typedef struct {
    I2C_TypeDef* Instance;
} I2C_HandleTypeDef;

#define I2C_MEMADD_SIZE_8BIT 0x00000001u

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef* hi2c, uint16_t DevAddress,
                                          uint8_t* pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef* hi2c, uint16_t DevAddress,
                                         uint8_t* pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef* hi2c, uint16_t DevAddress,
                                    uint16_t MemAddress, uint16_t MemAddSize,
                                    uint8_t* pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef* hi2c, uint16_t DevAddress,
                                   uint16_t MemAddress, uint16_t MemAddSize,
                                   uint8_t* pData, uint16_t Size, uint32_t Timeout);

/* ---------- TIM PWM stubs ---------- */
typedef struct {
    volatile uint32_t CCR1;
    volatile uint32_t CCR2;
    volatile uint32_t CCR3;
    volatile uint32_t CCR4;
} TIM_TypeDef;

typedef struct {
    TIM_TypeDef* Instance;
} TIM_HandleTypeDef;

#define TIM_CHANNEL_1 0x00000000u
#define TIM_CHANNEL_2 0x00000004u
#define TIM_CHANNEL_3 0x00000008u
#define TIM_CHANNEL_4 0x0000000Cu

static inline void __HAL_TIM_SET_COMPARE(TIM_HandleTypeDef* htim, uint32_t channel, uint32_t compare) {
    if ((htim == NULL) || (htim->Instance == NULL)) {
        return;
    }
    switch (channel) {
        case TIM_CHANNEL_1: htim->Instance->CCR1 = compare; break;
        case TIM_CHANNEL_2: htim->Instance->CCR2 = compare; break;
        case TIM_CHANNEL_3: htim->Instance->CCR3 = compare; break;
        case TIM_CHANNEL_4: htim->Instance->CCR4 = compare; break;
        default: break;
    }
}

HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef* htim, uint32_t Channel);
HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef* htim, uint32_t Channel);

/* ---------- FLASH stubs ---------- */
typedef struct {
    uint32_t  TypeErase;
    uintptr_t PageAddress;
    uint32_t  NbPages;
} FLASH_EraseInitTypeDef;

#define FLASH_TYPEERASE_PAGES      0x00u
#define FLASH_TYPEPROGRAM_HALFWORD 0x01u
#define FLASH_TYPEPROGRAM_WORD     0x02u

HAL_StatusTypeDef HAL_FLASH_Unlock(void);
HAL_StatusTypeDef HAL_FLASH_Lock(void);
HAL_StatusTypeDef HAL_FLASHEx_Erase(FLASH_EraseInitTypeDef* pEraseInit, uint32_t* PageError);
HAL_StatusTypeDef HAL_FLASH_Program(uint32_t TypeProgram, uintptr_t Address, uint64_t Data);

/* ---------- Tick stub ---------- */
uint32_t HAL_GetTick(void);

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_TESTS_STUBS_STM32F1XX_HAL_H_ */
