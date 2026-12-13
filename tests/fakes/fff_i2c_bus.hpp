#ifndef PLANTER_TESTS_FFF_I2C_BUS_HPP_
#define PLANTER_TESTS_FFF_I2C_BUS_HPP_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include <fff.h>
#include "i2c_bus.h"

DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_write,
                        struct i2c_bus*, uint8_t, const uint8_t*, size_t);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_read,
                        struct i2c_bus*, uint8_t, uint8_t*, size_t);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_mem_write,
                        struct i2c_bus*, uint8_t, uint8_t, const uint8_t*, size_t);
DECLARE_FAKE_VALUE_FUNC(driver_status_t, fake_i2c_mem_read,
                        struct i2c_bus*, uint8_t, uint8_t, uint8_t*, size_t);

namespace test_fakes {

struct I2cWriteRecord {
    uint8_t dev_addr{0u};
    bool has_reg{false};
    uint8_t reg_addr{0u};
    std::vector<uint8_t> data{};
};

struct I2cReadResponse {
    driver_status_t status{DRIVER_STATUS_OK};
    std::vector<uint8_t> data{};
};

/**
 * @brief FFF-backed struct i2c_bus that safely copies TX payloads and serves queued RX responses.
 *
 * Copying TX bytes in custom_fake avoids dangling pointers from stack-allocated
 * driver command buffers (e.g. sht4x_proxy.c, sh1106_proxy.c).
 */
class FffI2cBus {
public:
    FffI2cBus();

    /** @brief Reset all FFF fake histories, recorded writes, and queued responses. */
    void reset();

    /** @brief Obtain the C Virtual API handle to inject into drivers. */
    struct i2c_bus* handle() { return &bus_; }

    /** @brief Queue a return status for the next write/mem_write call (defaults to OK). */
    void enqueueWriteStatus(driver_status_t status);

    /** @brief Queue a payload + status for the next read/mem_read call. */
    void enqueueReadResponse(std::vector<uint8_t> bytes,
                             driver_status_t status = DRIVER_STATUS_OK);

    /** @brief All captured write and mem_write transactions with copied payloads. */
    const std::vector<I2cWriteRecord>& writes() const { return writes_; }

    /** @brief Register addresses requested by mem_read calls in order. */
    const std::vector<uint8_t>& memReadRegs() const { return mem_read_regs_; }

private:
    static FffI2cBus* active_;

    static driver_status_t writeImpl(struct i2c_bus* iface, uint8_t dev_addr,
                                     const uint8_t* data, size_t len);
    static driver_status_t readImpl(struct i2c_bus* iface, uint8_t dev_addr,
                                    uint8_t* data, size_t len);
    static driver_status_t memWriteImpl(struct i2c_bus* iface, uint8_t dev_addr,
                                        uint8_t reg_addr, const uint8_t* data, size_t len);
    static driver_status_t memReadImpl(struct i2c_bus* iface, uint8_t dev_addr,
                                       uint8_t reg_addr, uint8_t* data, size_t len);

    static const struct i2c_bus_ops kOps;
    struct i2c_bus bus_{&kOps};

    std::vector<I2cWriteRecord> writes_{};
    std::vector<uint8_t> mem_read_regs_{};
    std::deque<driver_status_t> write_statuses_{};
    std::deque<I2cReadResponse> read_responses_{};
};

} // namespace test_fakes

#endif /* PLANTER_TESTS_FFF_I2C_BUS_HPP_ */
