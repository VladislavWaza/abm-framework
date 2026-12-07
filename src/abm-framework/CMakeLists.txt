set(ABM_FRAMEWORK_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(core)
add_subdirectory(expr)
add_subdirectory(components)
add_subdirectory(common)
add_subdirectory(config)
add_subdirectory(plan)
add_subdirectory(systems)
add_subdirectory(sim)
add_subdirectory(io)
add_subdirectory(main)

add_library(abm-framework STATIC
  $<TARGET_OBJECTS:abm-core>
  $<TARGET_OBJECTS:abm-expr>
  $<TARGET_OBJECTS:abm-common>
  $<TARGET_OBJECTS:abm-config>
  $<TARGET_OBJECTS:abm-plan>
  $<TARGET_OBJECTS:abm-sim>
  $<TARGET_OBJECTS:abm-systems>
  $<TARGET_OBJECTS:abm-io>
  $<TARGET_OBJECTS:abm-register>
)

target_include_directories(abm-framework PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-framework PUBLIC abm-core abm-expr abm-sim abm-components abm-common abm-plan abm-systems abm-io abm-register yaml-cpp::yaml-cpp)
