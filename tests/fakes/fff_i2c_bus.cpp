#include "fakes/fff_i2c_bus.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_write,
                       struct i2c_bus*, uint8_t, const uint8_t*, size_t);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_read,
                       struct i2c_bus*, uint8_t, uint8_t*, size_t);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_mem_write,
                       struct i2c_bus*, uint8_t, uint8_t, const uint8_t*, size_t);
DEFINE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_mem_read,
                       struct i2c_bus*, uint8_t, uint8_t, uint8_t*, size_t);

namespace test_fakes {

FffI2cBus* FffI2cBus::active_ = nullptr;

const struct i2c_bus_ops FffI2cBus::kOps = {
    .write = fake_i2c_write,
    .read = fake_i2c_read,
    .mem_write = fake_i2c_mem_write,
    .mem_read = fake_i2c_mem_read,
};

FffI2cBus::FffI2cBus() {
    reset();
}

void FffI2cBus::reset() {
    active_ = this;

    RESET_FAKE(fake_i2c_write);
    RESET_FAKE(fake_i2c_read);
    RESET_FAKE(fake_i2c_mem_write);
    RESET_FAKE(fake_i2c_mem_read);
    FFF_RESET_HISTORY();

    fake_i2c_write_fake.custom_fake = &FffI2cBus::writeImpl;
    fake_i2c_read_fake.custom_fake = &FffI2cBus::readImpl;
    fake_i2c_mem_write_fake.custom_fake = &FffI2cBus::memWriteImpl;
    fake_i2c_mem_read_fake.custom_fake = &FffI2cBus::memReadImpl;

    writes_.clear();
    mem_read_regs_.clear();
    write_statuses_.clear();
    read_responses_.clear();
}

void FffI2cBus::enqueueWriteStatus(driver_status_t status) {
    write_statuses_.push_back(status);
}

void FffI2cBus::enqueueReadResponse(std::vector<uint8_t> bytes, driver_status_t status) {
    read_responses_.push_back(I2cReadResponse{status, std::move(bytes)});
}

driver_status_t FffI2cBus::writeImpl(struct i2c_bus* /*iface*/, uint8_t dev_addr,
                                     const uint8_t* data, size_t len) {
    if (active_ == nullptr) {
        return DRIVER_STATUS_ESTATE;
    }
    I2cWriteRecord rec{};
    rec.dev_addr = dev_addr;
    rec.has_reg = false;
    if ((data != nullptr) && (len > 0u)) {
        rec.data.assign(data, data + len);
    }
    active_->writes_.push_back(std::move(rec));

    if (!active_->write_statuses_.empty()) {
        const driver_status_t status = active_->write_statuses_.front();
        active_->write_statuses_.pop_front();
        return status;
    }
    return DRIVER_STATUS_OK;
}

driver_status_t FffI2cBus::readImpl(struct i2c_bus* /*iface*/, uint8_t /*dev_addr*/,
                                    uint8_t* data, size_t len) {
    if (active_ == nullptr) {
        return DRIVER_STATUS_ESTATE;
    }
    if (active_->read_responses_.empty()) {
        return DRIVER_STATUS_EIO;
    }
    I2cReadResponse resp = std::move(active_->read_responses_.front());
    active_->read_responses_.pop_front();

    if ((resp.status == DRIVER_STATUS_OK) && (data != nullptr) && (len > 0u)) {
        std::memset(data, 0, len);
        const size_t n = std::min(len, resp.data.size());
        if (n > 0u) {
            std::memcpy(data, resp.data.data(), n);
        }
    }
    return resp.status;
}

driver_status_t FffI2cBus::memWriteImpl(struct i2c_bus* /*iface*/, uint8_t dev_addr,
                                        uint8_t reg_addr, const uint8_t* data, size_t len) {
    if (active_ == nullptr) {
        return DRIVER_STATUS_ESTATE;
    }
    I2cWriteRecord rec{};
    rec.dev_addr = dev_addr;
    rec.has_reg = true;
    rec.reg_addr = reg_addr;
    if ((data != nullptr) && (len > 0u)) {
        rec.data.assign(data, data + len);
    }
    active_->writes_.push_back(std::move(rec));

    if (!active_->write_statuses_.empty()) {
        const driver_status_t status = active_->write_statuses_.front();
        active_->write_statuses_.pop_front();
        return status;
    }
    return DRIVER_STATUS_OK;
}

driver_status_t FffI2cBus::memReadImpl(struct i2c_bus* /*iface*/, uint8_t /*dev_addr*/,
                                       uint8_t reg_addr, uint8_t* data, size_t len) {
    if (active_ == nullptr) {
        return DRIVER_STATUS_ESTATE;
    }
    active_->mem_read_regs_.push_back(reg_addr);

    if (active_->read_responses_.empty()) {
        return DRIVER_STATUS_EIO;
    }
    I2cReadResponse resp = std::move(active_->read_responses_.front());
    active_->read_responses_.pop_front();

    if ((resp.status == DRIVER_STATUS_OK) && (data != nullptr) && (len > 0u)) {
        std::memset(data, 0, len);
        const size_t n = std::min(len, resp.data.size());
        if (n > 0u) {
            std::memcpy(data, resp.data.data(), n);
        }
    }
    return resp.status;
}

} // namespace test_fakes
