/**
 * @file mutex.cpp
 * @brief Host unit-test implementation of @ref rtos::Mutex and @ref rtos::CriticalSection.
 */

#include "mutex.hpp"

namespace rtos {

namespace {
uint8_t kInitializedSentinel = 0u;
uint32_t s_critical_depth = 0u;
} // namespace

bool Mutex::init() {
    handle_ = &kInitializedSentinel;
    return true;
}

bool Mutex::lock(uint32_t /*timeout_ms*/) {
    return true;
}

void Mutex::unlock() {}

CriticalSection::CriticalSection() : primask_(s_critical_depth) {
    ++s_critical_depth;
}

CriticalSection::~CriticalSection() {
    s_critical_depth = primask_;
}

} // namespace rtos
