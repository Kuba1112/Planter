#ifndef PLANTER_TESTS_BSP_MOCKS_HPP_
#define PLANTER_TESTS_BSP_MOCKS_HPP_

#include <gmock/gmock.h>

#include <cstddef>
#include <cstdint>

#include "ports/i_battery_adc.hpp"
#include "ports/i_ble_transport.hpp"
#include "ports/i_buttons.hpp"
#include "ports/i_flash_storage.hpp"
#include "ports/i_power_control.hpp"
#include "ports/i_pump_actuator.hpp"
#include "ports/i_soil_adc.hpp"
#include "ports/i_watchdog.hpp"

namespace test_mocks {

class MockFlashStorage : public domain::ports::IFlashStorage {
public:
    MOCK_METHOD(bool, load, (domain::ports::PersistedRecord& out), (const, override));
    MOCK_METHOD(bool, save, (const domain::ports::PersistedRecord& rec), (const, override));
    MOCK_METHOD(uint32_t, readBleEpoch, (), (const, override));
};

class MockSoilAdc : public domain::ports::ISoilAdc {
public:
    MOCK_METHOD(uint16_t, readRawFiltered, (), (override));
    MOCK_METHOD(void, setWatchdogThreshold, (uint16_t htr), (override));
    MOCK_METHOD(uint16_t, watchdogThreshold, (), (const, override));
};

class MockBatteryAdc : public domain::ports::IBatteryAdc {
public:
    MOCK_METHOD(uint16_t, readVoltageCentiV, (), (override));
    MOCK_METHOD(uint8_t, voltageToPercent, (uint16_t voltage_centi_v), (const, override));
};

class MockPumpActuator : public domain::ports::IPumpActuator {
public:
    MOCK_METHOD(void, softStart, (), (override));
    MOCK_METHOD(void, stop, (), (override));
};

class MockPowerControl : public domain::ports::IPowerControl {
public:
    MOCK_METHOD(void, sensorsPowerUp, (), (override));
    MOCK_METHOD(void, sensorsPowerDown, (), (override));
    MOCK_METHOD(uint32_t, rtcCounter, (), (const, override));
};

class MockBleTransport : public domain::ports::IBleTransport {
public:
    MOCK_METHOD(void, init, (), (override));
    MOCK_METHOD(uint32_t, readBackupCounter, (), (const, override));
    MOCK_METHOD(void, writeBackupCounter, (uint32_t value), (const, override));
    MOCK_METHOD(bool, transmitFrame, (const uint8_t* frame, size_t len), (override));
    MOCK_METHOD(bool, queryModuleInfo, (domain::ports::BleModuleInfo& out), (override));
};

class MockButtons : public domain::ports::IButtons {
public:
    MOCK_METHOD(bool, isPressed, (domain::ports::ButtonId btn), (const, override));
    MOCK_METHOD(bool, consumeClick, (domain::ports::ButtonId btn), (override));
    MOCK_METHOD(uint32_t, measureHoldMs, (domain::ports::ButtonId btn, uint32_t max_ms), (override));
    MOCK_METHOD(void, waitRelease, (domain::ports::ButtonId btn, uint32_t max_ms), (override));
};

class MockWatchdog : public domain::ports::IWatchdog {
public:
    MOCK_METHOD(void, kick, (), (override));
};

} // namespace test_mocks

#endif /* PLANTER_TESTS_BSP_MOCKS_HPP_ */
