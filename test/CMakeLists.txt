add_executable(ecs_core_test ecs_core_test.cpp)

target_link_libraries(ecs_core_test PRIVATE abm-framework GTest::gtest_main)

add_executable(reflection_test reflection_test.cpp)

target_link_libraries(reflection_test PRIVATE abm-framework GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(ecs_core_test)
gtest_discover_tests(reflection_test)
