add_library(abm-register OBJECT RegisterAll.cpp)

target_include_directories(abm-register PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-register PUBLIC abm-core)

set(TARGET_NAME abm-cli)

add_executable(${TARGET_NAME} main.cpp)

target_link_libraries(${TARGET_NAME}
  PRIVATE
    abm-register
)

set_target_properties(${TARGET_NAME} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
