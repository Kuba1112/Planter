add_library(planter_ui STATIC
    display_renderer.cpp
    ui_controller.cpp
)

target_include_directories(planter_ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(planter_ui PUBLIC
    planter_drivers
    planter_domain
)

target_link_libraries(planter_ui PRIVATE
    planter_build_options
)
