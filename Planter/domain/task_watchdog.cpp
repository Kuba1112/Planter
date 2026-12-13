/**
 * @file task_watchdog.cpp
 * @brief Implementation of @ref domain::TaskWatchdog.
 */

#include "task_watchdog.hpp"

namespace domain {

TaskWatchdog::TaskWatchdog(ports::IWatchdog& hw_wdg,
                           const ports::ISystemClock& clock,
                           rtos::Mutex& mutex)
    : hw_wdg_(hw_wdg), clock_(clock), mutex_(mutex) {}

size_t TaskWatchdog::indexOf(WatchdogTask task) {
    const size_t idx = static_cast<size_t>(task);
    return (idx < kNumTasks) ? idx : 0u;
}

void TaskWatchdog::setTaskRequired(WatchdogTask task, bool required) {
    rtos::LockGuard lock(mutex_);
    const size_t idx = indexOf(task);
    if (required && !required_[idx]) {
        last_checkin_ms_[idx] = clock_.nowMs();
    }
    required_[idx] = required;
}

void TaskWatchdog::checkin(WatchdogTask task) {
    rtos::LockGuard lock(mutex_);
    const size_t idx = indexOf(task);
    last_checkin_ms_[idx] = clock_.nowMs();
}

uint8_t TaskWatchdog::stalledMask() const {
    rtos::LockGuard lock(mutex_);
    const uint32_t now = clock_.nowMs();
    uint8_t mask = 0u;
    for (size_t i = 0u; i < kNumTasks; ++i) {
        if (required_[i] && ((now - last_checkin_ms_[i]) > timeout_ms_[i])) {
            mask |= static_cast<uint8_t>(1u << i);
        }
    }
    return mask;
}

bool TaskWatchdog::evaluateAndKick() {
    if (stalledMask() != 0u) {
        return false;
    }
    hw_wdg_.kick();
    return true;
}

void TaskWatchdog::kickForSleepBoundary() {
    checkin(WatchdogTask::Sensors);
    hw_wdg_.kick();
}

} // namespace domain
