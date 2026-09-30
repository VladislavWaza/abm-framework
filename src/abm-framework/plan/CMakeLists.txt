add_library(abm-plan OBJECT src/Planner.cpp src/DescriptorRegistry.cpp src/AggregationRegistry.cpp src/SimulationPlan.cpp src/Descriptors.cpp)

target_include_directories(abm-plan PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-plan PUBLIC abm-core abm-config abm-common)
