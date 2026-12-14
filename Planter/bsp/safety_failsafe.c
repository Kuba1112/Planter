/**
 * @file safety_failsafe.c
 * @brief Register-level emergency pump stop and .noinit fault/reset recorder.
 */

#include "safety_failsafe.h"
#include "stm32f1xx.h"

#define SAFETY_RECORD_MAGIC 0x504C4E54u /* "PLNT" */

__attribute__((section(".noinit")))
static safety_fault_record_t s_fault_record;

static volatile uint8_t s_pvd_brownout = 0u;

static uint32_t safety_compute_checksum(const safety_fault_record_t* r) {
    return r->magic ^ r->reset_count ^ r->last_rcc_csr ^
           r->last_fault_code ^ r->last_pc ^ r->last_lr ^ r->last_cfsr;
}

static int safety_record_is_valid(const safety_fault_record_t* r) {
    return (r->magic == SAFETY_RECORD_MAGIC) &&
           (r->checksum == safety_compute_checksum(r));
}

void Safety_EmergencyStopPump(void) {
    /* 1. Disable TIM2 CH4 PWM output if TIM2 clock is active. */
    if ((RCC->APB1ENR & RCC_APB1ENR_TIM2EN) != 0u) {
        TIM2->CCR4 = 0u;
        TIM2->CCER &= ~TIM_CCER_CC4E;
    }

    /* 2. Force PA3 (pump MOSFET gate) to push-pull GPIO output LOW. */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    uint32_t crl = GPIOA->CRL;
    crl &= ~(0xFu << 12u); /* Clear CNF3[1:0] and MODE3[1:0] */
    crl |= (0x2u << 12u);  /* Output mode 2 MHz, general purpose push-pull */
    GPIOA->CRL = crl;
    GPIOA->BRR = (1u << 3u);
}

void Safety_CaptureResetReason(void) {
    const uint32_t csr = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;

    if (!safety_record_is_valid(&s_fault_record)) {
        s_fault_record.magic = SAFETY_RECORD_MAGIC;
        s_fault_record.reset_count = 0u;
        s_fault_record.last_fault_code = SAFETY_FAULT_NONE;
        s_fault_record.last_pc = 0u;
        s_fault_record.last_lr = 0u;
        s_fault_record.last_cfsr = 0u;
    }

    s_fault_record.reset_count++;
    s_fault_record.last_rcc_csr = csr;
    s_fault_record.checksum = safety_compute_checksum(&s_fault_record);
}

void Safety_HandleFatalFault(safety_fault_code_t code, uint32_t pc, uint32_t lr) {
    __disable_irq();
    Safety_EmergencyStopPump();

    if (!safety_record_is_valid(&s_fault_record)) {
        s_fault_record.magic = SAFETY_RECORD_MAGIC;
        s_fault_record.reset_count = 0u;
        s_fault_record.last_rcc_csr = 0u;
    }

    s_fault_record.last_fault_code = (uint32_t)code;
    s_fault_record.last_pc = pc;
    s_fault_record.last_lr = lr;
    s_fault_record.last_cfsr = SCB->CFSR;
    s_fault_record.checksum = safety_compute_checksum(&s_fault_record);

#ifdef DEBUG
    /* Break into attached SWD debugger so developers can inspect the fault immediately. */
    if ((CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) != 0u) {
        __BKPT(0);
    }
#endif

    NVIC_SystemReset();
    for (;;) {}
}

void Safety_HandleFaultFromStack(const uint32_t* fault_stack, safety_fault_code_t code) {
    const uint32_t lr = (fault_stack != 0) ? fault_stack[5] : 0u;
    const uint32_t pc = (fault_stack != 0) ? fault_stack[6] : 0u;
    Safety_HandleFatalFault(code, pc, lr);
}

const safety_fault_record_t* Safety_GetFaultRecord(void) {
    return &s_fault_record;
}

const char* Safety_ResetReasonLabel(const safety_fault_record_t* rec) {
    if ((rec == 0) || !safety_record_is_valid(rec)) {
        return "UNKNOWN";
    }
    const uint32_t csr = rec->last_rcc_csr;
    if ((csr & RCC_CSR_IWDGRSTF) != 0u) {
        return "IWDG";
    }
    if ((csr & RCC_CSR_WWDGRSTF) != 0u) {
        return "WWDG";
    }
    if (((csr & RCC_CSR_SFTRSTF) != 0u) && (rec->last_fault_code != SAFETY_FAULT_NONE)) {
        switch ((safety_fault_code_t)rec->last_fault_code) {
            case SAFETY_FAULT_HARDFAULT:      return "HFAULT";
            case SAFETY_FAULT_MEMMANAGE:      return "MEMFLT";
            case SAFETY_FAULT_BUSFAULT:       return "BUSFLT";
            case SAFETY_FAULT_USAGEFAULT:     return "USGFLT";
            case SAFETY_FAULT_NMI:            return "NMI";
            case SAFETY_FAULT_ERROR_HANDLER:  return "ERRHDL";
            case SAFETY_FAULT_ASSERT:         return "ASSERT";
            case SAFETY_FAULT_STACK_OVERFLOW: return "STKOVF";
            case SAFETY_FAULT_MALLOC_FAILED:  return "MALLOC";
            default:                          return "FAULT";
        }
    }
    if ((csr & RCC_CSR_SFTRSTF) != 0u) {
        return "SOFT";
    }
    if ((csr & RCC_CSR_LPWRRSTF) != 0u) {
        return "LPWR";
    }
    if ((csr & RCC_CSR_PORRSTF) != 0u) {
        return "POR";
    }
    if ((csr & RCC_CSR_PINRSTF) != 0u) {
        return "PIN";
    }
    return "OK";
}

void Safety_InitPvd(void) {
    /* Enable PWR peripheral clock and select PLS[2:0] = 111 (Level 7: 2.78 V typ falling / 2.88 V rising). */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    uint32_t cr = PWR->CR;
    cr &= ~PWR_CR_PLS_Msk;
    cr |= PWR_CR_PLS_2V9 | PWR_CR_PVDE;
    PWR->CR = cr;

    /* Route PVD output to EXTI line 16 on both rising and falling edges. */
    EXTI->PR = (1u << 16u);
    EXTI->RTSR |= (1u << 16u);
    EXTI->FTSR |= (1u << 16u);
    EXTI->IMR |= (1u << 16u);

    s_pvd_brownout = ((PWR->CSR & PWR_CSR_PVDO) != 0u) ? 1u : 0u;
    if (s_pvd_brownout != 0u) {
        Safety_EmergencyStopPump();
    }

    NVIC_ClearPendingIRQ(PVD_IRQn);
    NVIC_SetPriority(PVD_IRQn, 0u);
    NVIC_EnableIRQ(PVD_IRQn);
}

void Safety_OnPvdIrq(void) {
    EXTI->PR = (1u << 16u);
    if ((PWR->CSR & PWR_CSR_PVDO) != 0u) {
        s_pvd_brownout = 1u;
        Safety_EmergencyStopPump();
    } else {
        s_pvd_brownout = 0u;
    }
}

uint8_t Safety_IsBrownoutActive(void) {
    return ((s_pvd_brownout != 0u) || ((PWR->CSR & PWR_CSR_PVDO) != 0u)) ? 1u : 0u;
}
