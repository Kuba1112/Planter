/**
 * @file task_watchdog.hpp
 * @brief Software task heartbeat supervisor gating hardware IWDG refreshes.
 */

#ifndef PLANTER_DOMAIN_TASK_WATCHDOG_HPP_
#define PLANTER_DOMAIN_TASK_WATCHDOG_HPP_

#include <array>
#include <cstddef>
#include <cstdint>
#include "mutex.hpp"
#include "ports/i_system_clock.hpp"
#include "ports/i_watchdog.hpp"

namespace domain {

/** @brief Supervised RTOS tasks. */
enum class WatchdogTask : uint8_t {
    Sensors  = 0,
    Gui      = 1,
    Ble      = 2,
    Watering = 3,
    Count    = 4
};

/**
 * @brief Tracks periodic heartbeats from active tasks and feeds the hardware
 *        watchdog only when every required task is responsive.
 */
class TaskWatchdog {
public:
    static constexpr size_t kNumTasks = static_cast<size_t>(WatchdogTask::Count);

    static constexpr std::array<uint32_t, kNumTasks> kDefaultTimeoutsMs = {{
        10000u, /* Sensors  (2 s awake poll) */
        15000u, /* Gui      (500 ms home refresh / 50 ms menu poll) */
        25000u, /* Ble      (15 s awake broadcast interval) */
        20000u  /* Watering (checked in pump & soak loops) */
    }};

    TaskWatchdog(ports::IWatchdog& hw_wdg,
                 const ports::ISystemClock& clock,
                 rtos::Mutex& mutex);

    /** @brief Enable or disable supervision for @p task (resets its timestamp on enable). */
    void setTaskRequired(WatchdogTask task, bool required);

    /** @brief Record a heartbeat from @p task at the current system timestamp. */
    void checkin(WatchdogTask task);

    /**
     * @brief Verify all required tasks checked in within their timeouts.
     *        Feeds hardware watchdog if and only if all required tasks are healthy.
     * @return true if healthy and hardware watchdog was kicked; false if any task stalled.
     */
    bool evaluateAndKick();

    /** @brief Unconditionally refresh hardware watchdog around MCU STOP entry/exit. */
    void kickForSleepBoundary();

    /** @return Bitmask of tasks that have exceeded their timeout (0 if all healthy). */
    uint8_t stalledMask() const;

private:
    static size_t indexOf(WatchdogTask task);

    ports::IWatchdog& hw_wdg_;
    const ports::ISystemClock& clock_;
    rtos::Mutex& mutex_;

    std::array<bool, kNumTasks> required_{false, false, false, false};
    std::array<uint32_t, kNumTasks> last_checkin_ms_{0u, 0u, 0u, 0u};
    std::array<uint32_t, kNumTasks> timeout_ms_{kDefaultTimeoutsMs};
};

} // namespace domain

#endif /* PLANTER_DOMAIN_TASK_WATCHDOG_HPP_ */
