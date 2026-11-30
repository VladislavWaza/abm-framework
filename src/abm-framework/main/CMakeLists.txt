add_library(abm-register OBJECT RegisterAll.cpp)

target_include_directories(abm-register PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-register PUBLIC abm-core abm-systems)

set(TARGET_NAME abm-sim-cli)
add_executable(${TARGET_NAME} main.cpp)
target_link_libraries(${TARGET_NAME} PRIVATE abm-framework)

set_target_properties(${TARGET_NAME} PROPERTIES
  OUTPUT_NAME abm-sim
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
