add_library(planter_crypto STATIC
    aes.c
    aes_ccm.c
)

target_include_directories(planter_crypto PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(planter_crypto PRIVATE planter_build_options)
