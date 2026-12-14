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

/* ---------- GPIO stubs ---------- */
typedef struct {
    volatile uint32_t ODR;
} GPIO_TypeDef;

typedef enum {
    GPIO_PIN_RESET = 0u,
    GPIO_PIN_SET   = 1u
} GPIO_PinState;

typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
} GPIO_InitTypeDef;

#define GPIO_MODE_ANALOG     0x03u
#define GPIO_MODE_OUTPUT_OD  0x11u
#define GPIO_NOPULL          0x00u
#define GPIO_SPEED_FREQ_LOW  0x02u
#define GPIO_PIN_0           (1u << 0u)
#define GPIO_PIN_1           (1u << 1u)
#define GPIO_PIN_2           (1u << 2u)
#define GPIO_PIN_6           (1u << 6u)
#define GPIO_PIN_7           (1u << 7u)
#define GPIO_PIN_13          (1u << 13u)
#define GPIO_PIN_14          (1u << 14u)
#define GPIO_PIN_15          (1u << 15u)

extern GPIO_TypeDef g_stub_gpioa;
extern GPIO_TypeDef g_stub_gpiob;
extern GPIO_TypeDef g_stub_gpioc;
extern GPIO_TypeDef g_stub_gpiod;
#define GPIOA (&g_stub_gpioa)
#define GPIOB (&g_stub_gpiob)
#define GPIOC (&g_stub_gpioc)
#define GPIOD (&g_stub_gpiod)
#define __HAL_RCC_GPIOC_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOD_CLK_ENABLE() ((void)0)

void          HAL_GPIO_Init(GPIO_TypeDef* GPIOx, GPIO_InitTypeDef* GPIO_Init);
void          HAL_GPIO_WritePin(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);

/* ---------- ADC stubs ---------- */
typedef struct {
    volatile uint32_t CR2;
    volatile uint32_t HTR;
    volatile uint32_t LTR;
} ADC_TypeDef;

#define ADC_CR2_TSVREFE            (1u << 23u)

typedef struct {
    ADC_TypeDef* Instance;
} ADC_HandleTypeDef;

typedef struct {
    uint32_t Channel;
    uint32_t Rank;
    uint32_t SamplingTime;
} ADC_ChannelConfTypeDef;

#define ADC_CHANNEL_2              2u
#define ADC_CHANNEL_7              7u
#define ADC_CHANNEL_VREFINT        17u
#define ADC_REGULAR_RANK_1         1u
#define ADC_SAMPLETIME_41CYCLES_5  4u
#define ADC_SAMPLETIME_239CYCLES_5 7u
#define ADC_FLAG_EOC               0x02u
#define ADC_FLAG_AWD               0x01u
#define ADC_FLAG_STRT              0x10u
#define __HAL_ADC_CLEAR_FLAG(hadc, flag) ((void)(hadc), (void)(flag))

HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef* hadc, ADC_ChannelConfTypeDef* sConfig);
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef* hadc);
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef* hadc);
HAL_StatusTypeDef HAL_ADCEx_Calibration_Start(ADC_HandleTypeDef* hadc);
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef* hadc, uint32_t Timeout);
uint32_t          HAL_ADC_GetValue(ADC_HandleTypeDef* hadc);

/* ---------- RTC / PWR / SysTick stubs ---------- */
typedef struct {
    volatile uint32_t CRL;
    volatile uint32_t PRLH;
    volatile uint32_t PRLL;
    volatile uint32_t CNTH;
    volatile uint32_t CNTL;
    volatile uint32_t ALRH;
    volatile uint32_t ALRL;
} RTC_TypeDef;

typedef struct {
    RTC_TypeDef* Instance;
} RTC_HandleTypeDef;

typedef struct {
    volatile uint32_t CTRL;
} SysTick_Type;

typedef struct {
    volatile uint32_t CR;
    volatile uint32_t CSR;
} PWR_TypeDef;

extern RTC_TypeDef g_stub_rtc;
extern SysTick_Type g_stub_systick;
extern PWR_TypeDef g_stub_pwr;
#define RTC     (&g_stub_rtc)
#define SysTick (&g_stub_systick)
#define PWR     (&g_stub_pwr)

#define PWR_CR_PVDE                 (1u << 4u)

#define RTC_CRL_RSF                 (1u << 3u)
#define RTC_CRL_CNF                 (1u << 4u)
#define RTC_CRL_RTOFF               (1u << 5u)
#define RTC_CRL_ALRF                (1u << 1u)
#define RTC_IT_ALRA                 0x02u
#define RTC_FLAG_ALRAF              0x02u
#define RTC_EXTI_LINE_ALARM_EVENT   0x01u
#define RTC_Alarm_IRQn              41
#define SysTick_CTRL_TICKINT_Msk    (1u << 1u)
#define PWR_LOWPOWERREGULATOR_ON    1u
#define PWR_STOPENTRY_WFI           1u

#define __HAL_RTC_ALARM_DISABLE_IT(hrtc, it)       ((void)(hrtc), (void)(it))
#define __HAL_RTC_ALARM_ENABLE_IT(hrtc, it)        ((void)(hrtc), (void)(it))
#define __HAL_RTC_ALARM_CLEAR_FLAG(hrtc, flag)     ((void)(hrtc), (void)(flag))
#define __HAL_RTC_EXTI_CLEAR_FLAG(line)            ((void)(line))
#define __HAL_RTC_ALARM_EXTI_CLEAR_FLAG()          ((void)0)
#define __HAL_RTC_ALARM_EXTI_ENABLE_IT()           ((void)0)
#define __HAL_RTC_ALARM_EXTI_ENABLE_RISING_EDGE()  ((void)0)

void HAL_DBGMCU_DisableDBGStopMode(void);
void HAL_NVIC_ClearPendingIRQ(int IRQn);
void HAL_SuspendTick(void);
void HAL_ResumeTick(void);
void HAL_PWR_EnterSTOPMode(uint32_t Regulator, uint8_t STOPEntry);
void HAL_PWR_EnableBkUpAccess(void);

#define RTC_BKP_DR1 1u
#define RTC_BKP_DR2 2u
uint32_t HAL_RTCEx_BKUPRead(RTC_HandleTypeDef* hrtc, uint32_t BackupRegister);
void     HAL_RTCEx_BKUPWrite(RTC_HandleTypeDef* hrtc, uint32_t BackupRegister, uint32_t Data);

/* ---------- UART stubs ---------- */
typedef struct {
    volatile uint32_t SR;
    volatile uint32_t DR;
} USART_TypeDef;

typedef struct {
    USART_TypeDef* Instance;
    volatile uint32_t gState;
} UART_HandleTypeDef;

#define HAL_UART_STATE_READY 0x20u
#define HAL_UART_STATE_BUSY  0x21u
#define UART_FLAG_TC         (1u << 6u)
#define RESET                0u
#define SET                  1u

#define __HAL_UART_GET_FLAG(huart, flag) (((huart)->Instance != NULL) ? (((huart)->Instance->SR & (flag)) ? SET : RESET) : SET)
#define __HAL_UART_CLEAR_OREFLAG(huart)  ((void)(huart))

HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef* huart, const uint8_t* pData, uint16_t Size);
HAL_StatusTypeDef HAL_UART_Receive(UART_HandleTypeDef* huart, uint8_t* pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef* huart, uint8_t* pData, uint16_t Size);
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef* huart);

/* ---------- I2C stubs ---------- */
typedef struct {
    volatile uint32_t CR1;
} I2C_TypeDef;

typedef struct {
    I2C_TypeDef* Instance;
} I2C_HandleTypeDef;

#define I2C_MEMADD_SIZE_8BIT 0x00000001u

HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef* hi2c);
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef* hi2c);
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
