/**
 * @file mutex.hpp
 * @brief Lightweight RAII Mutex, LockGuard, and CriticalSection wrappers.
 *
 * Platform-specific implementations reside in rtos/stm32/mutex.cpp (CMSIS-RTOS v2
 * + Cortex-M PRIMASK) and rtos/host/mutex.cpp (host unit tests).
 */

#ifndef PLANTER_RTOS_MUTEX_HPP_
#define PLANTER_RTOS_MUTEX_HPP_

#include <cstdint>

namespace rtos {

/**
 * @brief Non-copyable wrapper around a platform mutex handle.
 */
class Mutex {
public:
    static constexpr uint32_t kWaitForever = 0xFFFFFFFFu;

    Mutex() = default;
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    /**
     * @brief Create the underlying RTOS mutex (call after osKernelInitialize).
     * @return true if mutex creation succeeded.
     */
    bool init();

    /**
     * @brief Acquire the mutex (must not be called from ISR).
     * @param timeout_ms Timeout in ticks/ms (default: kWaitForever).
     * @return true if acquired (or if scheduler is not running yet).
     */
    bool lock(uint32_t timeout_ms = kWaitForever);

    /**
     * @brief Release the previously acquired mutex.
     */
    void unlock();

private:
    void* handle_{nullptr};
};

/**
 * @brief RAII scope guard that locks a @ref Mutex on construction and unlocks on destruction.
 */
class LockGuard {
public:
    explicit LockGuard(Mutex& mutex, uint32_t timeout_ms = Mutex::kWaitForever)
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
 * @brief RAII critical section saving and restoring interrupt state (safe for nested calls).
 */
class CriticalSection {
public:
    CriticalSection();
    ~CriticalSection();

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;

private:
    uint32_t primask_{0u};
};

/**
 * @brief RAII scheduler suspension guard (prevents task preemption while keeping ISRs active).
 *
 * Ideal for multi-millisecond operations like internal Flash erase/program where HAL_GetTick()
 * must keep advancing while other RTOS tasks must not preempt.
 */
class SchedulerLock {
public:
    SchedulerLock();
    ~SchedulerLock();

    SchedulerLock(const SchedulerLock&) = delete;
    SchedulerLock& operator=(const SchedulerLock&) = delete;

private:
    bool suspended_{false};
};

} // namespace rtos

#endif /* PLANTER_RTOS_MUTEX_HPP_ */
