#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "config/ConfigTypes.h"

namespace
{

using namespace abm::config;

/// @brief Вид значения и доступ «как есть» для всех видов дерева.
TEST(Value, KeepsKindAndValueAsIs)
{
  EXPECT_EQ(Value::Type::Null, Value{}.type());
  EXPECT_EQ(Value::Type::Boolean, Value{true}.type());
  EXPECT_EQ(Value::Type::Integer, Value{std::int64_t{3}}.type());
  EXPECT_EQ(Value::Type::Real, Value{0.5}.type());
  EXPECT_EQ(Value::Type::Text, Value{std::string{"x"}}.type());
  EXPECT_EQ(Value::Type::List, Value{std::vector<Value>{}}.type());
  const Value value{std::map<std::string, Value>{}};
  EXPECT_EQ(Value::Type::Map, value.type());

  EXPECT_TRUE(Value{true}.asBoolean());
  EXPECT_EQ(std::int64_t{3}, Value{std::int64_t{3}}.asInteger());
  EXPECT_DOUBLE_EQ(0.5, Value{0.5}.asReal());
  EXPECT_EQ("x", Value{std::string{"x"}}.asText());
}

} // namespace
