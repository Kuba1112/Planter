/**
 * @file mutex.cpp
 * @brief STM32 / CMSIS-RTOS v2 implementation of @ref rtos::Mutex, @ref rtos::CriticalSection,
 *        and @ref rtos::SchedulerLock.
 */

#include "mutex.hpp"
#include "FreeRTOS.h"
#include "cmsis_os.h"
#include "stm32f1xx.h"
#include "task.h"

namespace rtos {

bool Mutex::init() {
    if (handle_ == nullptr) {
        handle_ = osMutexNew(nullptr);
    }
    return handle_ != nullptr;
}

bool Mutex::lock(uint32_t timeout_ms) {
    if (handle_ == nullptr) {
        return true;
    }
    return osMutexAcquire(static_cast<osMutexId_t>(handle_), timeout_ms) == osOK;
}

void Mutex::unlock() {
    if (handle_ != nullptr) {
        (void)osMutexRelease(static_cast<osMutexId_t>(handle_));
    }
}

CriticalSection::CriticalSection() : primask_(__get_PRIMASK()) {
    __disable_irq();
}

CriticalSection::~CriticalSection() {
    __set_PRIMASK(primask_);
}

SchedulerLock::SchedulerLock() {
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskSuspendAll();
        suspended_ = true;
    }
}

SchedulerLock::~SchedulerLock() {
    if (suspended_) {
        (void)xTaskResumeAll();
    }
}

} // namespace rtos
