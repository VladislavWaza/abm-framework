set(ABM_FRAMEWORK_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(core)
add_subdirectory(sim)
add_subdirectory(components)
add_subdirectory(common)
add_subdirectory(config)
add_subdirectory(main)

add_library(abm-framework STATIC $<TARGET_OBJECTS:abm-config>)

target_include_directories(abm-framework PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-framework PUBLIC abm-core abm-sim abm-components abm-common yaml-cpp::yaml-cpp)
