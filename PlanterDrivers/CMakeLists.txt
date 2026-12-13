add_library(planter_drivers STATIC
    SHT4x/sht4x_proxy.c
    SHT4x/sht4x_adapter.c
    TSL25911/tsl25911_proxy.c
    TSL25911/tsl25911_adapter.c
    SH1106/sh1106_proxy.c
    SH1106/sh1106_adapter.c
)

target_include_directories(planter_drivers PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/SHT4x
    ${CMAKE_CURRENT_SOURCE_DIR}/TSL25911
    ${CMAKE_CURRENT_SOURCE_DIR}/SH1106
)

target_link_libraries(planter_drivers PRIVATE planter_build_options)
