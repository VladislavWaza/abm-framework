add_executable(reflection_test reflection_test.cpp)

target_link_libraries(reflection_test PRIVATE abm-framework GTest::gtest_main)

add_executable(config_test config_test.cpp)

target_link_libraries(config_test PRIVATE abm-framework GTest::gtest_main)

target_compile_definitions(config_test PRIVATE ABM_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/config")

add_executable(plan_test plan_test.cpp)

target_link_libraries(plan_test PRIVATE abm-framework GTest::gtest_main)

add_executable(value_test value_test.cpp)

target_link_libraries(value_test PRIVATE abm-framework GTest::gtest_main)

add_executable(core_value_test core_value_test.cpp)

target_link_libraries(core_value_test PRIVATE abm-framework GTest::gtest_main)

add_executable(aggregation_service_test aggregation_service_test.cpp)

target_link_libraries(aggregation_service_test PRIVATE abm-framework GTest::gtest_main)

add_executable(registry_test registry_test.cpp)

target_link_libraries(registry_test PRIVATE abm-framework GTest::gtest_main)

add_executable(builtin_expressions_test builtin_expressions_test.cpp)

target_link_libraries(builtin_expressions_test PRIVATE abm-framework GTest::gtest_main)

add_executable(aggregation_test aggregation_test.cpp)

target_link_libraries(aggregation_test PRIVATE abm-framework GTest::gtest_main)

add_executable(random_test random_test.cpp)

target_link_libraries(random_test PRIVATE abm-framework GTest::gtest_main)

add_executable(bass_system_test bass_system_test.cpp)

target_link_libraries(bass_system_test PRIVATE abm-framework GTest::gtest_main)

add_executable(sim_runtime_test sim_runtime_test.cpp)

target_link_libraries(sim_runtime_test PRIVATE abm-framework GTest::gtest_main)

add_executable(metrics_test metrics_test.cpp)

target_link_libraries(metrics_test PRIVATE abm-framework GTest::gtest_main)

add_executable(csv_writer_test csv_writer_test.cpp)

target_link_libraries(csv_writer_test PRIVATE abm-framework GTest::gtest_main)

add_executable(metric_table_test metric_table_test.cpp)

target_link_libraries(metric_table_test PRIVATE abm-framework GTest::gtest_main)

add_executable(log_test log_test.cpp)

target_link_libraries(log_test PRIVATE abm-framework GTest::gtest_main)

add_executable(expr_test expr_test.cpp)

target_link_libraries(expr_test PRIVATE abm-framework GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(reflection_test)
gtest_discover_tests(config_test)
gtest_discover_tests(plan_test)
gtest_discover_tests(value_test)
gtest_discover_tests(core_value_test)
gtest_discover_tests(aggregation_service_test)
gtest_discover_tests(registry_test)
gtest_discover_tests(builtin_expressions_test)
gtest_discover_tests(aggregation_test)
gtest_discover_tests(random_test)
gtest_discover_tests(bass_system_test)
gtest_discover_tests(sim_runtime_test)
gtest_discover_tests(metrics_test)
gtest_discover_tests(csv_writer_test)
gtest_discover_tests(metric_table_test)
gtest_discover_tests(log_test)
gtest_discover_tests(expr_test)
