add_library(abm-core INTERFACE)

target_include_directories(abm-core INTERFACE ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-core INTERFACE EnTT::EnTT)
