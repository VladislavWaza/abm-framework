add_library(abm-common OBJECT src/Random.cpp)

target_include_directories(abm-common PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-common PUBLIC abm-core)
