if(PLANTER_BUILD_TESTS)
    add_library(planter_rtos STATIC
        host/mutex.cpp
    )
else()
    add_library(planter_rtos STATIC
        stm32/mutex.cpp
    )
    target_include_directories(planter_rtos PRIVATE
        ${CMAKE_SOURCE_DIR}/Core/Inc
        ${CMAKE_SOURCE_DIR}/Planter/bsp
        ${CMAKE_SOURCE_DIR}/Drivers/STM32F1xx_HAL_Driver/Inc
        ${CMAKE_SOURCE_DIR}/Drivers/STM32F1xx_HAL_Driver/Inc/Legacy
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F1xx/Include
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Include
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/FreeRTOS/Source/include
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM3
    )
    target_compile_definitions(planter_rtos PRIVATE
        USE_HAL_DRIVER
        STM32F103xB
    )
endif()

target_include_directories(planter_rtos PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(planter_rtos PRIVATE planter_build_options)
