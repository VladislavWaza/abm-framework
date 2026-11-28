add_library(abm-sim OBJECT src/SimulationBuilder.cpp src/Runner.cpp)

target_include_directories(abm-sim PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-sim PUBLIC abm-core abm-common abm-plan abm-systems)
