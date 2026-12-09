/**
 * @file task_flags.hpp
 * @brief Type-safe thread flag definitions and CMSIS-RTOS v2 helpers.
 */

#ifndef PLANTER_RTOS_TASK_FLAGS_HPP_
#define PLANTER_RTOS_TASK_FLAGS_HPP_

#include <cstdint>
#include "cmsis_os.h"

namespace rtos {

/** @brief Thread flags handled by GuiTask. */
enum class GuiFlag : uint32_t {
    Wakeup   = (1u << 0),
    Settings = (1u << 1),
    Details  = (1u << 2),
    Data     = (1u << 3),
    All      = Wakeup | Settings | Details | Data
};

/** @brief Thread flags handled by WateringTask. */
enum class WateringFlag : uint32_t {
    Start = (1u << 4)
};

/** @brief Thread flags handled by BleTask. */
enum class BleFlag : uint32_t {
    Send = (1u << 5)
};

/** @brief Convert a typed flag enum to its raw uint32_t bitmask. */
template <typename FlagEnum>
constexpr uint32_t toMask(FlagEnum flag) {
    return static_cast<uint32_t>(flag);
}

/**
 * @brief Type-safe wrapper for signaling and waiting on CMSIS-RTOS v2 thread flags.
 */
template <typename FlagEnum>
class ThreadFlags {
public:
    /** @brief Bind this wrapper to an existing RTOS thread handle. */
    void bind(osThreadId_t thread) { thread_ = thread; }

    /**
     * @brief Set a flag bit on the bound thread (ISR-safe).
     * @param flag Flag bit to set.
     */
    void set(FlagEnum flag) const {
        if (thread_ != nullptr) {
            (void)osThreadFlagsSet(thread_, toMask(flag));
        }
    }

    /**
     * @brief Clear flag bits on the currently executing thread.
     * @param mask Bitmask of flags to clear.
     */
    static void clear(uint32_t mask) {
        (void)osThreadFlagsClear(mask);
    }

    /**
     * @brief Wait for any flag in @p mask on the currently executing thread.
     * @param mask       Bitmask of flags to wait for.
     * @param timeout_ms Timeout in ms (or osWaitForever).
     * @return Received flag bits, or 0 on timeout/error.
     */
    static uint32_t waitAny(uint32_t mask, uint32_t timeout_ms) {
        const uint32_t res = osThreadFlagsWait(mask, osFlagsWaitAny, timeout_ms);
        if ((res == osFlagsErrorTimeout) || ((res & osFlagsError) != 0u)) {
            return 0u;
        }
        return res;
    }

private:
    osThreadId_t thread_{nullptr};
};

} // namespace rtos

#endif /* PLANTER_RTOS_TASK_FLAGS_HPP_ */
