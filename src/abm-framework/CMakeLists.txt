add_library(abm-framework INTERFACE)

target_include_directories(abm-framework INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(abm-framework INTERFACE EnTT::EnTT)

add_subdirectory(main)