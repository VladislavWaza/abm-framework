add_library(abm-sim INTERFACE)

target_include_directories(abm-sim INTERFACE ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-sim INTERFACE abm-core)
