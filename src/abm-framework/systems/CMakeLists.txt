add_library(abm-systems OBJECT src/BassSystem.cpp src/MetricsSystem.cpp src/ParameterUpdateSystem.cpp)

target_include_directories(abm-systems PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-systems PUBLIC abm-core abm-common abm-components abm-expr abm-plan)
