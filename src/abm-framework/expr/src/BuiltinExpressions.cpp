#include "expr/BuiltinExpressions.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <type_traits>
#include <variant>

#include "common/Random.h"
#include "core/Value.h"

namespace abm::expr
{

namespace
{

/// Модуль значения с сохранением его типа.
/// @param arguments Аргументы функции.
/// @return Модуль первого аргумента.
core::Value absolute(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::visit(
    [](const auto value) -> core::Value
    {
      using T = std::decay_t<decltype(value)>;

      if constexpr(std::is_same_v<T, bool>)
        return std::int64_t{value};
      else if constexpr(std::is_same_v<T, std::int64_t>)
        return value < 0 ? -value : value;
      else
        return std::fabs(value);
    },
    arguments.front());
}

/// Меньшее из двух значений; дробное, если хоть одно дробное.
/// @param arguments Два значения.
/// @return Меньшее значение.
core::Value minimum(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 2u);

  if(!core::isReal(arguments[0]) && !core::isReal(arguments[1]))
  {
    const std::int64_t left = core::toInteger(arguments[0]);
    const std::int64_t right = core::toInteger(arguments[1]);

    return left < right ? left : right;
  }

  return std::fmin(core::toReal(arguments[0]), core::toReal(arguments[1]));
}

/// Большее из двух значений; дробное, если хоть одно дробное.
/// @param arguments Два значения.
/// @return Большее значение.
core::Value maximum(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 2u);

  if(!core::isReal(arguments[0]) && !core::isReal(arguments[1]))
  {
    const std::int64_t left = core::toInteger(arguments[0]);
    const std::int64_t right = core::toInteger(arguments[1]);

    return left > right ? left : right;
  }

  return std::fmax(core::toReal(arguments[0]), core::toReal(arguments[1]));
}

/// Выборка из равномерного распределения на [from, to).
/// @param arguments Границы интервала.
/// @param random Поток случайных чисел.
/// @return Выборка.
core::Value uniformSample(const core::FunctionArguments arguments, common::Random& random)
{
  const double from = core::toReal(arguments[0]);
  const double to = core::toReal(arguments[1]);

  assert(from <= to);

  return from + (to - from) * random.uniform();
}

/// Выборка из нормального распределения методом Бокса — Мюллера.
/// @param arguments Математическое ожидание и стандартное отклонение.
/// @param random Поток случайных чисел.
/// @return Выборка.
core::Value normalSample(const core::FunctionArguments arguments, common::Random& random)
{
  const double mean = core::toReal(arguments[0]);
  const double deviation = core::toReal(arguments[1]);

  assert(deviation >= 0.0);

  const double first = 1.0 - random.uniform();
  const double second = random.uniform();
  const double normal = std::sqrt(-2.0 * std::log(first)) * std::cos(2.0 * std::numbers::pi * second);

  return mean + deviation * normal;
}

/// Выборка из логнормального распределения.
/// @param arguments Параметры нормального распределения для логарифма.
/// @param random Поток случайных чисел.
/// @return Выборка.
core::Value lognormalSample(const core::FunctionArguments arguments, common::Random& random)
{
  return std::exp(std::get<double>(normalSample(arguments, random)));
}

/// Выборка из экспоненциального распределения.
/// @param arguments Интенсивность lambda.
/// @param random Поток случайных чисел.
/// @return Выборка.
core::Value exponentialSample(const core::FunctionArguments arguments, common::Random& random)
{
  const double rate = core::toReal(arguments[0]);

  assert(rate > 0.0);

  return -std::log(1.0 - random.uniform()) / rate;
}

/// Выборка из бета-распределения алгоритмом Джонка.
/// @param arguments Параметры alpha и beta.
/// @param random Поток случайных чисел.
/// @return Выборка.
core::Value betaSample(const core::FunctionArguments arguments, common::Random& random)
{
  const double alpha = core::toReal(arguments[0]);
  const double beta = core::toReal(arguments[1]);

  assert(alpha > 0.0);
  assert(beta > 0.0);

  while(true)
  {
    const double left = std::pow(random.uniform(), 1.0 / alpha);
    const double right = std::pow(random.uniform(), 1.0 / beta);

    if(left + right <= 1.0)
      return left / (left + right);
  }
}

} // namespace

void registerBuiltinExpressions(abm::core::DescriptorRegistry& registry)
{
  registry.registerFunctionDescriptor("abs", abm::core::FunctionDescriptor{1, &absolute});
  registry.registerFunctionDescriptor("min", abm::core::FunctionDescriptor{2, &minimum});
  registry.registerFunctionDescriptor("max", abm::core::FunctionDescriptor{2, &maximum});

  registry.registerDistributionDescriptor("uniform", abm::core::DistributionDescriptor{2, &uniformSample});
  registry.registerDistributionDescriptor("normal", abm::core::DistributionDescriptor{2, &normalSample});
  registry.registerDistributionDescriptor("lognormal", abm::core::DistributionDescriptor{2, &lognormalSample});
  registry.registerDistributionDescriptor("exponential", abm::core::DistributionDescriptor{1, &exponentialSample});
  registry.registerDistributionDescriptor("beta", abm::core::DistributionDescriptor{2, &betaSample});
}

} // namespace abm::expr
