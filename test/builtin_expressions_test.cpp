#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "common/Random.h"
#include "core/DescriptorRegistry.h"
#include "core/Value.h"
#include "expr/BuiltinExpressions.h"

namespace
{

/// Выборка распределения по имени.
abm::core::Value sample(abm::core::DescriptorRegistry& registry, const std::string_view name,
                        const std::initializer_list<abm::core::Value> arguments, abm::common::Random& random)
{
  const abm::core::DistributionDescriptor* descriptor = registry.getDistributionDescriptor(name);
  EXPECT_NE(nullptr, descriptor) << name;

  const std::vector<abm::core::Value> values{arguments};

  return descriptor->sample(abm::core::FunctionArguments{values}, random);
}

/// Заполнить реестр встроенными механизмами выражений.
void registerBuiltins(abm::core::DescriptorRegistry& registry)
{
  abm::expr::registerBuiltinExpressions(registry);
}

} // namespace

// недопустимые параметры распределения дают NaN, а не висящий цикл или inf.
TEST(BuiltinExpressions, ReturnsNaNForInvalidParameters)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  abm::common::Random random{7};

  struct Case
  {
    const char* name;
    std::initializer_list<abm::core::Value> arguments;
  }; // struct Case

  const Case cases[] = {
    {"uniform", {2.0, 1.0}},
    {"normal", {0.0, -1.0}},
    {"lognormal", {0.0, -1.0}},
    {"exponential", {0.0}},
    {"exponential", {-1.0}},
    {"beta", {0.0, 1.0}},
    {"beta", {-1.0, 1.0}},
  };

  for(const Case& item : cases)
  {
    const abm::core::Value value = sample(registry, item.name, item.arguments, random);

    ASSERT_TRUE(std::holds_alternative<double>(value)) << item.name;
    EXPECT_TRUE(std::isnan(std::get<double>(value))) << item.name;
  }
}

// выборки попадают в носитель своего распределения.
TEST(BuiltinExpressions, SamplesWithinSupport)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  abm::common::Random random{7};

  for(int index = 0; index < 100; ++index)
  {
    const double uniform = std::get<double>(sample(registry, "uniform", {2.0, 5.0}, random));
    EXPECT_GE(uniform, 2.0);
    EXPECT_LT(uniform, 5.0);

    EXPECT_GT(std::get<double>(sample(registry, "exponential", {2.0}, random)), 0.0);
    EXPECT_GT(std::get<double>(sample(registry, "lognormal", {0.0, 1.0}, random)), 0.0);

    const double beta = std::get<double>(sample(registry, "beta", {2.0, 3.0}, random));
    EXPECT_GT(beta, 0.0);
    EXPECT_LT(beta, 1.0);

    EXPECT_DOUBLE_EQ(0.5, std::get<double>(sample(registry, "normal", {0.5, 0.0}, random)));
  }
}
