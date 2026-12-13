#include "fakes/fff_display.hpp"

#include <utility>

DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_display_clear, struct display*);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_display_set_cursor, struct display*, uint8_t, uint8_t);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_display_write_data, struct display*, const uint8_t*, size_t);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_display_set_contrast, struct display*, uint8_t);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_display_sleep, struct display*);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_display_wakeup, struct display*);

namespace test_fakes {

FffDisplay* FffDisplay::active_ = nullptr;

const struct display_ops FffDisplay::kOps = {
    .clear = fake_display_clear,
    .set_cursor = fake_display_set_cursor,
    .write_data = fake_display_write_data,
    .set_contrast = fake_display_set_contrast,
    .sleep = fake_display_sleep,
    .wakeup = fake_display_wakeup,
};

FffDisplay::FffDisplay() {
    reset();
}

void FffDisplay::reset() {
    active_ = this;

    RESET_FAKE(fake_display_clear);
    RESET_FAKE(fake_display_set_cursor);
    RESET_FAKE(fake_display_write_data);
    RESET_FAKE(fake_display_set_contrast);
    RESET_FAKE(fake_display_sleep);
    RESET_FAKE(fake_display_wakeup);
    FFF_RESET_HISTORY();

    fake_display_clear_fake.return_val = DRIVER_STATUS_OK;
    fake_display_set_contrast_fake.return_val = DRIVER_STATUS_OK;
    fake_display_sleep_fake.return_val = DRIVER_STATUS_OK;
    fake_display_wakeup_fake.return_val = DRIVER_STATUS_OK;
    fake_display_set_cursor_fake.custom_fake = &FffDisplay::setCursorImpl;
    fake_display_write_data_fake.custom_fake = &FffDisplay::writeDataImpl;

    current_page_ = 0u;
    current_col_ = 0u;
    writes_.clear();
}

driver_status_t FffDisplay::setCursorImpl(struct display* /*iface*/, uint8_t page, uint8_t col) {
    if (active_ != nullptr) {
        active_->current_page_ = page;
        active_->current_col_ = col;
    }
    return DRIVER_STATUS_OK;
}

driver_status_t FffDisplay::writeDataImpl(struct display* /*iface*/, const uint8_t* data, size_t len) {
    if (active_ != nullptr) {
        DisplayPageWrite w{};
        w.page = active_->current_page_;
        w.col = active_->current_col_;
        if ((data != nullptr) && (len > 0u)) {
            w.data.assign(data, data + len);
        }
        active_->writes_.push_back(std::move(w));
    }
    return DRIVER_STATUS_OK;
}

} // namespace test_fakes
