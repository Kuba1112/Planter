# Set the minimum version of CMake that can be used
cmake_minimum_required(VERSION 3.20)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Project definition
project(PlantCareFinal)

# Enable CMake support for ASM and C/CPP languages
enable_language(C ASM)

set(BUILD_UNIT_0_NAME PlantCareFinal)

# Create an executable object type
add_executable(${BUILD_UNIT_0_NAME})

# STM32CubeIDE for Visual Studio Code managed CMake file
include(cmake/vscode_generated.cmake)

# Compiler options
target_compile_options(${BUILD_UNIT_0_NAME} PRIVATE
  # User defined compiler options
)

# Linker options
target_link_options(${BUILD_UNIT_0_NAME} PRIVATE 
  # User defined linker options
)

# Add sources to executable/library
target_sources(${BUILD_UNIT_0_NAME} PRIVATE
  # User defined sources
  Core/Src/stm32f1xx_hal_timebase_tim.c
  Core/Src/freertos.c
  Middlewares/Third_Party/FreeRTOS/Source/croutine.c
  Middlewares/Third_Party/FreeRTOS/Source/event_groups.c
  Middlewares/Third_Party/FreeRTOS/Source/list.c
  Middlewares/Third_Party/FreeRTOS/Source/queue.c
  Middlewares/Third_Party/FreeRTOS/Source/stream_buffer.c
  Middlewares/Third_Party/FreeRTOS/Source/tasks.c
  Middlewares/Third_Party/FreeRTOS/Source/timers.c
  Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2/cmsis_os2.c
  Middlewares/Third_Party/FreeRTOS/Source/portable/MemMang/heap_4.c
  Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM3/port.c
  Planter/_AppLogic/AppLogic.c
  Planter/_AppLogic/Task_gui.c
  Planter/_AppLogic/Task_sensors.c
  Planter/_AppLogic/Task_watering.c
  Planter/Screen/Lcd.c
  Planter/Screen/Lcd_graphics.c
  Planter/Air_Sensor/air_sens.c
  Planter/Soil_Sensor/soil_sens.c
  Planter/Light_Sensor/light_sens.c
  Planter/System/helpers.c
  Planter/System/watering.c
  Planter/System/settings.c
  Planter/System/plants.c

  # User drivers
  PlanterDrivers/SH1106/sh1106.c
  PlanterDrivers/SH1106/sh1106_shim.c
  PlanterDrivers/SHT4x/sht4x.c
  PlanterDrivers/SHT4x/sht4x_shim.c
  PlanterDrivers/TSL25911/tsl25911.c
  PlanterDrivers/TSL25911/tsl25911_shim.c
)

# Add include directories
target_include_directories(${BUILD_UNIT_0_NAME} PRIVATE
  # User defined include directories
  Middlewares/Third_Party/FreeRTOS/Source/include
  Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2
  Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM3
  Planter/_AppLogic
  Planter/Screen
  Planter/Air_Sensor
  Planter/Soil_Sensor
  Planter/Light_Sensor
  Planter/System

  # User drivers include directories
  PlanterDrivers/SH1106
  PlanterDrivers/SHT4x
  PlanterDrivers/TSL25911
)

# Link math library
target_link_libraries(${BUILD_UNIT_0_NAME} PRIVATE m)
