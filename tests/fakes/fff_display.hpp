#ifndef PLANTER_TESTS_FFF_DISPLAY_HPP_
#define PLANTER_TESTS_FFF_DISPLAY_HPP_

#include <cstddef>
#include <cstdint>
#include <vector>

#include <fff.h>
#include "display.h"

DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_display_clear, struct display*);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_display_set_cursor, struct display*, uint8_t, uint8_t);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_display_write_data, struct display*, const uint8_t*, size_t);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_display_set_contrast, struct display*, uint8_t);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_display_sleep, struct display*);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_display_wakeup, struct display*);

namespace test_fakes {

struct DisplayPageWrite {
    uint8_t page{0u};
    uint8_t col{0u};
    std::vector<uint8_t> data{};
};

/**
 * @brief FFF-backed struct display capturing cursor + pixel-page transfers.
 */
class FffDisplay {
public:
    FffDisplay();

    void reset();
    struct display* handle() { return &disp_; }

    const std::vector<DisplayPageWrite>& writes() const { return writes_; }
    void clearCapturedWrites() { writes_.clear(); }

private:
    static FffDisplay* active_;

    static driver_status_t setCursorImpl(struct display* iface, uint8_t page, uint8_t col);
    static driver_status_t writeDataImpl(struct display* iface, const uint8_t* data, size_t len);

    static const struct display_ops kOps;
    struct display disp_{&kOps};

    uint8_t current_page_{0u};
    uint8_t current_col_{0u};
    std::vector<DisplayPageWrite> writes_{};
};

} // namespace test_fakes

#endif /* PLANTER_TESTS_FFF_DISPLAY_HPP_ */
