#ifndef PLANTER_TESTS_RTOS_HOST_INSPECT_HPP_
#define PLANTER_TESTS_RTOS_HOST_INSPECT_HPP_

#include <cstdint>

namespace rtos::host_stats {
extern uint32_t g_mutex_locks;
extern uint32_t g_mutex_unlocks;
extern uint32_t g_critical_enters;
extern uint32_t g_scheduler_locks;
void reset();
} // namespace rtos::host_stats

#endif /* PLANTER_TESTS_RTOS_HOST_INSPECT_HPP_ */
