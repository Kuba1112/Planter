/**
 * @file mutex.hpp
 * @brief Lightweight RAII Mutex and LockGuard wrappers over CMSIS-RTOS v2.
 */

#ifndef PLANTER_RTOS_MUTEX_HPP_
#define PLANTER_RTOS_MUTEX_HPP_

#include <cstdint>
#include "cmsis_os.h"
#include "stm32f1xx.h"

namespace rtos {

/**
 * @brief Non-copyable wrapper around a CMSIS-RTOS v2 mutex handle.
 */
class Mutex {
public:
    Mutex() = default;
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    /**
     * @brief Create the underlying RTOS mutex (call after osKernelInitialize).
     * @return true if mutex creation succeeded.
     */
    bool init() {
        if (handle_ == nullptr) {
            handle_ = osMutexNew(nullptr);
        }
        return handle_ != nullptr;
    }

    /**
     * @brief Acquire the mutex (must not be called from ISR).
     * @param timeout_ms Timeout in ticks/ms (default: osWaitForever).
     * @return true if acquired (or if scheduler is not running yet).
     */
    bool lock(uint32_t timeout_ms = osWaitForever) {
        if (handle_ == nullptr) {
            return true;
        }
        return osMutexAcquire(handle_, timeout_ms) == osOK;
    }

    /**
     * @brief Release the previously acquired mutex.
     */
    void unlock() {
        if (handle_ != nullptr) {
            (void)osMutexRelease(handle_);
        }
    }

private:
    osMutexId_t handle_{nullptr};
};

/**
 * @brief RAII scope guard that locks a @ref Mutex on construction and unlocks on destruction.
 */
class LockGuard {
public:
    explicit LockGuard(Mutex& mutex, uint32_t timeout_ms = osWaitForever)
        : mutex_(mutex), locked_(mutex_.lock(timeout_ms)) {}

    ~LockGuard() {
        if (locked_) {
            mutex_.unlock();
        }
    }

    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;

    /** @return true if the mutex was successfully acquired. */
    bool isLocked() const { return locked_; }

private:
    Mutex& mutex_;
    bool locked_;
};

/**
 * @brief RAII critical section saving and restoring PRIMASK (safe for nested calls).
 */
class CriticalSection {
public:
    CriticalSection() : primask_(__get_PRIMASK()) {
        __disable_irq();
    }

    ~CriticalSection() {
        __set_PRIMASK(primask_);
    }

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    uint32_t primask_;
};

} // namespace rtos

#endif /* PLANTER_RTOS_MUTEX_HPP_ */
