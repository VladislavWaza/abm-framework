add_library(abm-core OBJECT src/Descriptors.cpp src/DescriptorRegistry.cpp)

target_include_directories(abm-core PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-core PUBLIC EnTT::EnTT)
