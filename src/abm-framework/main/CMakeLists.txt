set(TARGET_NAME abm-cli)

add_executable(${TARGET_NAME} main.cpp)

target_link_libraries(${TARGET_NAME}
  PRIVATE
    EnTT::EnTT
)

set_target_properties(${TARGET_NAME} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
