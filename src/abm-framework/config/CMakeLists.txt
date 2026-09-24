add_library(abm-config STATIC ConfigLoader.cpp)

target_include_directories(abm-config PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-config PUBLIC yaml-cpp::yaml-cpp)
