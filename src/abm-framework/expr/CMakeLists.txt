add_library(abm-expr OBJECT src/AgentContext.cpp src/AggregationService.cpp src/BuiltinExpressions.cpp src/Expression.cpp src/ExpressionParser.cpp src/StepContext.cpp)

target_include_directories(abm-expr PUBLIC ${ABM_FRAMEWORK_INCLUDE_DIR})

target_link_libraries(abm-expr PUBLIC abm-common abm-core)
