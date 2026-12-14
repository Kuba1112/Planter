/**
 * @file safety_failsafe.h
 * @brief Register-level emergency pump cutoff and .noinit fault/reset diagnostics.
 *
 * Pure C header usable from Cortex-M exception handlers, FreeRTOS hooks, and main.c.
 */

#ifndef PLANTER_BSP_SAFETY_FAILSAFE_H_
#define PLANTER_BSP_SAFETY_FAILSAFE_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Fatal fault codes stored in .noinit RAM across warm resets. */
typedef enum {
    SAFETY_FAULT_NONE           = 0u,
    SAFETY_FAULT_HARDFAULT      = 1u,
    SAFETY_FAULT_MEMMANAGE      = 2u,
    SAFETY_FAULT_BUSFAULT       = 3u,
    SAFETY_FAULT_USAGEFAULT     = 4u,
    SAFETY_FAULT_NMI            = 5u,
    SAFETY_FAULT_ERROR_HANDLER  = 6u,
    SAFETY_FAULT_ASSERT         = 7u,
    SAFETY_FAULT_STACK_OVERFLOW = 8u,
    SAFETY_FAULT_MALLOC_FAILED  = 9u
} safety_fault_code_t;

/** @brief Diagnostics record retained across warm resets in .noinit RAM. */
typedef struct {
    uint32_t magic;
    uint32_t reset_count;
    uint32_t last_rcc_csr;
    uint32_t last_fault_code;
    uint32_t last_pc;
    uint32_t last_lr;
    uint32_t last_cfsr;
    uint32_t checksum;
} safety_fault_record_t;

/**
 * @brief Immediately force the water pump OFF via direct CMSIS registers (TIM2 + PA3).
 *
 * Safe to invoke from HardFault, NMI, ISR, or RTOS hooks without HAL/RTOS calls.
 */
void Safety_EmergencyStopPump(void);

/**
 * @brief Capture hardware reset flags (RCC->CSR) into .noinit RAM and clear CSR flags.
 */
void Safety_CaptureResetReason(void);

/**
 * @brief Cut pump power, persist fault context in .noinit RAM, and reset the MCU.
 */
void Safety_HandleFatalFault(safety_fault_code_t code, uint32_t pc, uint32_t lr);

/**
 * @brief Extract stacked LR (index 5) and PC (index 6) from Cortex-M3 exception frame
 *        and delegate to @ref Safety_HandleFatalFault.
 */
void Safety_HandleFaultFromStack(const uint32_t* fault_stack, safety_fault_code_t code);

/**
 * @brief Return pointer to the current diagnostics record in .noinit RAM.
 */
const safety_fault_record_t* Safety_GetFaultRecord(void);

/**
 * @brief Return a compact human-readable label for the latest reset/fault cause (for OLED UI).
 */
const char* Safety_ResetReasonLabel(const safety_fault_record_t* rec);

/**
 * @brief Configure STM32 PVD at highest threshold (PLS=111 / Level 7: ~2.78V falling, ~2.88V rising)
 *        on EXTI line 16 with highest NVIC priority.
 */
void Safety_InitPvd(void);

/**
 * @brief PVD interrupt handler callback: cuts pump power on brownout and tracks live brownout state.
 */
void Safety_OnPvdIrq(void);

/**
 * @return Non-zero when VDD is below the PVD brownout threshold (blocks Flash writes).
 */
uint8_t Safety_IsBrownoutActive(void);

#ifdef __cplusplus
}
#endif

#endif /* PLANTER_BSP_SAFETY_FAILSAFE_H_ */
