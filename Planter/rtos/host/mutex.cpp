/**
 * @file mutex.cpp
 * @brief Host unit-test implementation of @ref rtos::Mutex, @ref rtos::CriticalSection,
 *        and @ref rtos::SchedulerLock with lightweight call counters for assertions.
 */

#include "mutex.hpp"

namespace rtos {

namespace host_stats {
uint32_t g_mutex_locks = 0u;
uint32_t g_mutex_unlocks = 0u;
uint32_t g_critical_enters = 0u;
uint32_t g_scheduler_locks = 0u;

void reset() {
    g_mutex_locks = 0u;
    g_mutex_unlocks = 0u;
    g_critical_enters = 0u;
    g_scheduler_locks = 0u;
}
} // namespace host_stats

namespace {
uint8_t kInitializedSentinel = 0u;
uint32_t s_critical_depth = 0u;
uint32_t s_scheduler_depth = 0u;
} // namespace

bool Mutex::init() {
    handle_ = &kInitializedSentinel;
    return true;
}

bool Mutex::lock(uint32_t /*timeout_ms*/) {
    ++host_stats::g_mutex_locks;
    return true;
}

void Mutex::unlock() {
    ++host_stats::g_mutex_unlocks;
}

CriticalSection::CriticalSection() : primask_(s_critical_depth) {
    ++s_critical_depth;
    ++host_stats::g_critical_enters;
}

CriticalSection::~CriticalSection() {
    s_critical_depth = primask_;
}

SchedulerLock::SchedulerLock() : suspended_(true) {
    ++s_scheduler_depth;
    ++host_stats::g_scheduler_locks;
}

SchedulerLock::~SchedulerLock() {
    if (suspended_ && (s_scheduler_depth > 0u)) {
        --s_scheduler_depth;
    }
}

} // namespace rtos
