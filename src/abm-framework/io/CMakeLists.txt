add_library(abm-io OBJECT src/CsvWriter.cpp src/MetricTable.cpp)

target_include_directories(abm-io PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-io PUBLIC abm-common abm-plan abm-systems)
