add_library(planter_domain STATIC
    plant_stats.cpp
    settings.cpp
    telemetry_store.cpp
    sensor_service.cpp
    watering_controller.cpp
    bthome_service.cpp
    task_watchdog.cpp
)

target_include_directories(planter_domain PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(planter_domain PUBLIC
    planter_drivers
    planter_crypto
    planter_rtos
)

target_link_libraries(planter_domain PRIVATE
    planter_build_options
)
