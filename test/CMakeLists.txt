add_executable(ecs_core_test ecs_core_test.cpp)

target_link_libraries(ecs_core_test PRIVATE abm-framework GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(ecs_core_test)
