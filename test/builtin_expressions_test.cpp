#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "common/Random.h"
#include "core/DescriptorRegistry.h"
#include "core/Value.h"
#include "expr/BuiltinExpressions.h"

namespace
{

/// Вычислить функцию по имени.
abm::core::Value call(abm::core::DescriptorRegistry& registry, const std::string_view name,
                      const std::initializer_list<abm::core::Value> arguments)
{
  const abm::core::FunctionDescriptor* descriptor = registry.getFunctionDescriptor(name);
  EXPECT_NE(nullptr, descriptor) << name;

  const std::vector<abm::core::Value> values{arguments};

  return descriptor->apply(abm::core::FunctionArguments{values});
}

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

// математические функции зарегистрированы с ожидаемой арностью.
TEST(BuiltinExpressions, RegistersMathFunctions)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  struct Case
  {
    const char* name;
    std::size_t arity;
  }; // struct Case

  const Case cases[] = {
    {"pow", 2u},      {"sqrt", 1u},  {"ln", 1u},    {"log", 2u},   {"log10", 1u},
    {"log2", 1u},     {"sin", 1u},   {"cos", 1u},   {"exp", 1u},   {"logistic", 1u},
    {"clamp", 3u},    {"round", 2u}, {"floor", 2u}, {"ceil", 2u},
  };

  for(const Case& item : cases)
  {
    const abm::core::FunctionDescriptor* descriptor = registry.getFunctionDescriptor(item.name);

    ASSERT_NE(nullptr, descriptor) << item.name;
    EXPECT_EQ(item.arity, descriptor->arity) << item.name;
  }
}

// pow понимает дробные и отрицательные показатели; sqrt и логарифмы считают по своим правилам.
TEST(BuiltinExpressions, ComputesPowersRootsAndLogarithms)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  EXPECT_DOUBLE_EQ(1024.0, std::get<double>(call(registry, "pow", {std::int64_t{2}, std::int64_t{10}})));
  EXPECT_DOUBLE_EQ(3.0, std::get<double>(call(registry, "pow", {std::int64_t{9}, 0.5})));
  EXPECT_DOUBLE_EQ(0.25, std::get<double>(call(registry, "pow", {std::int64_t{2}, std::int64_t{-2}})));
  EXPECT_DOUBLE_EQ(-8.0, std::get<double>(call(registry, "pow", {std::int64_t{-2}, std::int64_t{3}})));
  EXPECT_TRUE(std::isnan(std::get<double>(call(registry, "pow", {std::int64_t{-4}, 0.5}))));

  EXPECT_DOUBLE_EQ(3.0, std::get<double>(call(registry, "sqrt", {std::int64_t{9}})));
  EXPECT_TRUE(std::isnan(std::get<double>(call(registry, "sqrt", {std::int64_t{-1}}))));

  EXPECT_NEAR(1.0, std::get<double>(call(registry, "ln", {std::numbers::e})), 1e-12);
  EXPECT_NEAR(2.0, std::get<double>(call(registry, "log", {std::int64_t{100}, std::int64_t{10}})), 1e-12);
  EXPECT_NEAR(3.0, std::get<double>(call(registry, "log", {std::int64_t{8}, std::int64_t{2}})), 1e-12);
  EXPECT_NEAR(3.0, std::get<double>(call(registry, "log10", {std::int64_t{1000}})), 1e-12);
  EXPECT_NEAR(3.0, std::get<double>(call(registry, "log2", {std::int64_t{8}})), 1e-12);
  EXPECT_TRUE(std::isnan(std::get<double>(call(registry, "log", {std::int64_t{100}, std::int64_t{1}}))));
  EXPECT_TRUE(std::isnan(std::get<double>(call(registry, "log", {std::int64_t{100}, std::int64_t{0}}))));
}

// тригонометрия, экспонента и логистика работают в общепринятых областях.
TEST(BuiltinExpressions, ComputesTrigonometryExponentialAndLogistic)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  EXPECT_DOUBLE_EQ(0.0, std::get<double>(call(registry, "sin", {std::int64_t{0}})));
  EXPECT_DOUBLE_EQ(1.0, std::get<double>(call(registry, "cos", {std::int64_t{0}})));
  EXPECT_NEAR(1.0, std::get<double>(call(registry, "sin", {std::numbers::pi / 2.0})), 1e-12);
  EXPECT_DOUBLE_EQ(1.0, std::get<double>(call(registry, "exp", {std::int64_t{0}})));
  EXPECT_NEAR(std::numbers::e, std::get<double>(call(registry, "exp", {std::int64_t{1}})), 1e-12);
  EXPECT_DOUBLE_EQ(0.5, std::get<double>(call(registry, "logistic", {std::int64_t{0}})));
  EXPECT_NEAR(1.0, std::get<double>(call(registry, "logistic", {std::int64_t{100}})), 1e-12);
  EXPECT_NEAR(0.0, std::get<double>(call(registry, "logistic", {std::int64_t{-100}})), 1e-12);
}

// clamp ограничивает значение и сохраняет целый тип при целых аргументах.
TEST(BuiltinExpressions, ClampsValues)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  const abm::core::Value lower = call(registry, "clamp", {std::int64_t{-1}, std::int64_t{0}, std::int64_t{3}});
  ASSERT_TRUE(std::holds_alternative<std::int64_t>(lower));
  EXPECT_EQ(std::int64_t{0}, std::get<std::int64_t>(lower));

  const abm::core::Value upper = call(registry, "clamp", {std::int64_t{5}, std::int64_t{0}, std::int64_t{3}});
  ASSERT_TRUE(std::holds_alternative<std::int64_t>(upper));
  EXPECT_EQ(std::int64_t{3}, std::get<std::int64_t>(upper));

  const abm::core::Value inside = call(registry, "clamp", {std::int64_t{2}, std::int64_t{0}, std::int64_t{3}});
  ASSERT_TRUE(std::holds_alternative<std::int64_t>(inside));
  EXPECT_EQ(std::int64_t{2}, std::get<std::int64_t>(inside));

  EXPECT_DOUBLE_EQ(1.0, std::get<double>(call(registry, "clamp", {2.5, 0.0, 1.0})));
  EXPECT_TRUE(std::isnan(std::get<double>(
    call(registry, "clamp", {std::int64_t{1}, std::int64_t{3}, std::int64_t{0}}))));
}

// округление принимает число десятичных знаков; отрицательное значение округляет до десятков и сотен.
TEST(BuiltinExpressions, RoundsToDecimalDigits)
{
  abm::core::DescriptorRegistry registry;
  registerBuiltins(registry);

  EXPECT_DOUBLE_EQ(1.24, std::get<double>(call(registry, "round", {1.236, std::int64_t{2}})));
  EXPECT_NEAR(1200.0, std::get<double>(call(registry, "round", {1234.0, std::int64_t{-2}})), 1e-9);
  EXPECT_DOUBLE_EQ(2.0, std::get<double>(call(registry, "round", {1.5, std::int64_t{0}})));
  EXPECT_DOUBLE_EQ(-2.0, std::get<double>(call(registry, "round", {-1.5, std::int64_t{0}})));

  EXPECT_DOUBLE_EQ(1.2, std::get<double>(call(registry, "floor", {1.29, std::int64_t{1}})));
  EXPECT_DOUBLE_EQ(1.3, std::get<double>(call(registry, "ceil", {1.21, std::int64_t{1}})));
  EXPECT_DOUBLE_EQ(-1.3, std::get<double>(call(registry, "floor", {-1.21, std::int64_t{1}})));
  EXPECT_DOUBLE_EQ(-1.2, std::get<double>(call(registry, "ceil", {-1.29, std::int64_t{1}})));
  EXPECT_NEAR(1200.0, std::get<double>(call(registry, "floor", {1234.0, std::int64_t{-2}})), 1e-9);
  EXPECT_NEAR(1300.0, std::get<double>(call(registry, "ceil", {1201.0, std::int64_t{-2}})), 1e-9);

  EXPECT_TRUE(std::isnan(std::get<double>(call(registry, "round", {1.2, 1.5}))));
  EXPECT_TRUE(std::isnan(std::get<double>(call(registry, "round", {1.2, std::int64_t{400}}))));
}
