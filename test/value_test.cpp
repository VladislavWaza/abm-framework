#include <cstdint>
#include <limits>
#include <map>
#include <optional>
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

/// @brief Приведение к bool: логическое, 0/1, true/false; прочее — нельзя.
TEST(Value, CoercesToBoolean)
{
  EXPECT_EQ(std::optional<bool>{true}, Value{true}.toBoolean());
  EXPECT_EQ(std::optional<bool>{false}, Value{false}.toBoolean());
  EXPECT_EQ(std::optional<bool>{true}, Value{std::int64_t{1}}.toBoolean());
  EXPECT_EQ(std::optional<bool>{false}, Value{std::int64_t{0}}.toBoolean());
  EXPECT_EQ(std::optional<bool>{true}, Value{1.0}.toBoolean());
  EXPECT_EQ(std::optional<bool>{false}, Value{0.0}.toBoolean());

  EXPECT_FALSE(Value{std::int64_t{2}}.toBoolean().has_value());
  EXPECT_FALSE(Value{0.5}.toBoolean().has_value());
  EXPECT_FALSE(Value{std::string{"true"}}.toBoolean().has_value());
  EXPECT_FALSE(Value{}.toBoolean().has_value());
}

/// @brief Приведение к целому: число, дробное усекается; вне int64 и не число — нельзя.
TEST(Value, CoercesToInteger)
{
  EXPECT_EQ(std::optional<std::int64_t>{3}, Value{std::int64_t{3}}.toInteger());
  EXPECT_EQ(std::optional<std::int64_t>{2}, Value{2.7}.toInteger());
  EXPECT_EQ(std::optional<std::int64_t>{-2}, Value{-2.7}.toInteger());
  EXPECT_EQ(std::optional<std::int64_t>{std::numeric_limits<std::int64_t>::min()},
            Value{static_cast<double>(std::numeric_limits<std::int64_t>::min())}.toInteger());

  EXPECT_FALSE(Value{1e30}.toInteger().has_value());
  EXPECT_FALSE(Value{std::numeric_limits<double>::infinity()}.toInteger().has_value());
  EXPECT_FALSE(Value{std::numeric_limits<double>::quiet_NaN()}.toInteger().has_value());
  EXPECT_FALSE(Value{std::string{"3"}}.toInteger().has_value());
  EXPECT_FALSE(Value{true}.toInteger().has_value());
  EXPECT_FALSE(Value{}.toInteger().has_value());
}

/// @brief Приведение к вещественному: целое расширяется, вещественное — как есть; прочее — нельзя.
TEST(Value, CoercesToReal)
{
  EXPECT_EQ(std::optional<double>{3.0}, Value{std::int64_t{3}}.toReal());
  EXPECT_EQ(std::optional<double>{0.5}, Value{0.5}.toReal());

  EXPECT_FALSE(Value{std::string{"0.5"}}.toReal().has_value());
  EXPECT_FALSE(Value{true}.toReal().has_value());
  EXPECT_FALSE(Value{}.toReal().has_value());
}

/// @brief Дробная часть видна только у вещественного значения с ненулевой дробью.
TEST(Value, DetectsFractionalReal)
{
  EXPECT_TRUE(Value{0.5}.isFractional());
  EXPECT_FALSE(Value{2.0}.isFractional());
  EXPECT_FALSE(Value{std::int64_t{2}}.isFractional());
  EXPECT_FALSE(Value{std::string{"0.5"}}.isFractional());
}

} // namespace
