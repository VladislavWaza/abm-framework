add_library(abm-config OBJECT src/ConfigLoader.cpp src/ConfigTypes.cpp)

target_include_directories(abm-config PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-config PUBLIC abm-common yaml-cpp::yaml-cpp)
