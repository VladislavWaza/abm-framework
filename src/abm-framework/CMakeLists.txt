set(ABM_FRAMEWORK_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(core)
add_subdirectory(sim)
add_subdirectory(components)
add_subdirectory(config)
add_subdirectory(main)

# TODO Header-only until compiled sources appear, then becomes a STATIC library.
add_library(abm-framework INTERFACE)

target_link_libraries(abm-framework INTERFACE abm-core abm-sim abm-components abm-config)
