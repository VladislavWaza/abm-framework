#include <cstdint>

#include <gtest/gtest.h>

#include "core/Value.h"

// правила приведения значения поля: bool, целое, дробное и признаки дробности.
TEST(CoreValue, ConvertsAndDetectsReal)
{
  EXPECT_DOUBLE_EQ(1.0, abm::core::toReal(abm::core::Value{true}));
  EXPECT_DOUBLE_EQ(0.0, abm::core::toReal(abm::core::Value{false}));
  EXPECT_DOUBLE_EQ(3.0, abm::core::toReal(abm::core::Value{std::int64_t{3}}));

  EXPECT_EQ(std::int64_t{2}, abm::core::toInteger(abm::core::Value{2.7}));
  EXPECT_EQ(std::int64_t{-2}, abm::core::toInteger(abm::core::Value{-2.7}));
  EXPECT_EQ(std::int64_t{1}, abm::core::toInteger(abm::core::Value{true}));

  EXPECT_TRUE(abm::core::toBoolean(abm::core::Value{0.5}));
  EXPECT_FALSE(abm::core::toBoolean(abm::core::Value{std::int64_t{0}}));

  EXPECT_DOUBLE_EQ(3.0, abm::core::toArithmetic<double>(abm::core::Value{std::int64_t{3}}));
  EXPECT_EQ(std::int32_t{2}, abm::core::toArithmetic<std::int32_t>(abm::core::Value{2.9}));
  EXPECT_TRUE(abm::core::toArithmetic<bool>(abm::core::Value{0.5}));

  EXPECT_TRUE(abm::core::isReal(abm::core::Value{0.5}));
  EXPECT_FALSE(abm::core::isReal(abm::core::Value{std::int64_t{1}}));

  EXPECT_TRUE(abm::core::hasFraction(abm::core::Value{0.5}));
  EXPECT_FALSE(abm::core::hasFraction(abm::core::Value{2.0}));
  EXPECT_FALSE(abm::core::hasFraction(abm::core::Value{std::int64_t{2}}));
}
