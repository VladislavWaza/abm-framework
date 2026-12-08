add_library(abm-plan OBJECT src/Compiler.cpp src/Planner.cpp src/SimulationPlan.cpp)

target_include_directories(abm-plan PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-plan PUBLIC abm-core abm-config abm-common abm-expr)
