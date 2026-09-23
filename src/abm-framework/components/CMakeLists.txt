add_library(abm-components INTERFACE)

target_include_directories(abm-components INTERFACE ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-components INTERFACE abm-core)
