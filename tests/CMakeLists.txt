include(FetchContent)
include(GoogleTest)

# ---------------------------------------------------------------------------------
# External test frameworks: GoogleTest/GoogleMock + FFF (Fake Function Framework)
# ---------------------------------------------------------------------------------
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
    GIT_SHALLOW    TRUE
)

FetchContent_Declare(
    fff
    GIT_REPOSITORY https://github.com/meekrosoft/fff.git
    GIT_TAG        v1.1
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(googletest fff)

# Isolate fff.h in its own include directory so meekrosoft/fff's bundled legacy
# gtest/ directory never shadows GoogleTest's <gtest/gtest.h>.
set(FFF_ISOLATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/fff_include")
configure_file("${fff_SOURCE_DIR}/fff.h" "${FFF_ISOLATED_INCLUDE_DIR}/fff.h" COPYONLY)

add_library(fff INTERFACE)
target_include_directories(fff INTERFACE "${FFF_ISOLATED_INCLUDE_DIR}")

# ---------------------------------------------------------------------------------
# Layer 0 Unit Tests: PlanterDrivers (FFF), Crypto (AES-CCM), DisplayRenderer (FFF)
# ---------------------------------------------------------------------------------
add_executable(planter_layer0_tests
    fakes/fff_globals.cpp
    fakes/fff_i2c_bus.cpp
    fakes/fff_display.cpp
    crypto/test_aes_ccm.cpp
    drivers/test_sht4x.cpp
    drivers/test_tsl25911.cpp
    drivers/test_sh1106.cpp
    ui/test_format_utils.cpp
    ui/test_display_renderer.cpp
)

target_include_directories(planter_layer0_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(planter_layer0_tests PRIVATE
    planter_drivers
    planter_crypto
    planter_ui
    fff
    GTest::gmock_main
    planter_build_options
)

gtest_discover_tests(planter_layer0_tests)

# ---------------------------------------------------------------------------------
# Domain & Coordinator Unit Tests (GTest + GoogleMock + FFF + Host RTOS)
# ---------------------------------------------------------------------------------
add_executable(planter_domain_tests
    fakes/fff_globals.cpp
    domain/test_plant_stats.cpp
    domain/test_telemetry_store.cpp
    domain/test_settings.cpp
    domain/test_sensor_service.cpp
    domain/test_watering_controller.cpp
    domain/test_bthome_service.cpp
    domain/test_ble_bridge_protocol.cpp
    domain/test_task_watchdog.cpp
    app/test_system_coordinator.cpp
    app/test_fw_info.cpp
    ${CMAKE_SOURCE_DIR}/Planter/app/fw_info.cpp
)

target_include_directories(planter_domain_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/Planter/app
    ${PLANTER_GENERATED_DIR}
)

target_link_libraries(planter_domain_tests PRIVATE
    planter_domain
    fff
    GTest::gmock_main
    planter_build_options
)

gtest_discover_tests(planter_domain_tests)

# ---------------------------------------------------------------------------------
# BSP Unit Tests (GTest + FFF against STM32 HAL stubs)
# ---------------------------------------------------------------------------------
add_executable(planter_bsp_tests
    fakes/fff_globals.cpp
    fakes/fff_hal.cpp
    bsp/test_battery_adc.cpp
    bsp/test_soil_adc.cpp
    bsp/test_stm32_i2c_bus.cpp
    bsp/test_pump_actuator.cpp
    bsp/test_flash_storage.cpp
    bsp/test_factory_data.cpp
    bsp/test_power_control.cpp
    bsp/test_ble_uart.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/battery_adc.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/soil_adc.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/stm32_i2c_bus.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/pump_actuator.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/flash_storage.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/factory_data.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/power_control.cpp
    ${CMAKE_SOURCE_DIR}/Planter/bsp/ble_uart.cpp
)

target_include_directories(planter_bsp_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_SOURCE_DIR}/Planter/bsp
    ${CMAKE_SOURCE_DIR}/Planter/domain
)

target_link_libraries(planter_bsp_tests PRIVATE
    planter_drivers
    planter_rtos
    fff
    GTest::gmock_main
    planter_build_options
)

gtest_discover_tests(planter_bsp_tests)

# ---------------------------------------------------------------------------------
# UI Controller Unit Tests (GTest + GoogleMock + FFF Display)
# ---------------------------------------------------------------------------------
add_executable(planter_ui_tests
    fakes/fff_globals.cpp
    fakes/fff_display.cpp
    ui/test_ui_controller.cpp
)

target_include_directories(planter_ui_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(planter_ui_tests PRIVATE
    planter_ui
    fff
    GTest::gmock_main
    planter_build_options
)

gtest_discover_tests(planter_ui_tests)
