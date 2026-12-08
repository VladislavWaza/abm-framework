#include "expr/BuiltinExpressions.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <type_traits>
#include <variant>

#include "common/Random.h"
#include "core/Value.h"

namespace abm::expr
{

namespace
{

/// Значение, которым помечаются недопустимые параметры распределения.
constexpr double INVALID_PARAMETER = std::numeric_limits<double>::quiet_NaN();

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
/// @return Выборка; NaN при from > to.
core::Value uniformSample(const core::FunctionArguments arguments, common::Random& random)
{
  assert(arguments.size() == 2u);

  const double from = core::toReal(arguments[0]);
  const double to = core::toReal(arguments[1]);

  if(!(from <= to))
    return INVALID_PARAMETER;

  return from + (to - from) * random.uniform();
}

/// Выборка из нормального распределения методом Бокса — Мюллера.
/// @param arguments Математическое ожидание и стандартное отклонение.
/// @param random Поток случайных чисел.
/// @return Выборка; NaN при недопустимых параметрах.
core::Value normalSample(const core::FunctionArguments arguments, common::Random& random)
{
  assert(arguments.size() == 2u);

  const double mean = core::toReal(arguments[0]);
  const double deviation = core::toReal(arguments[1]);

  if(!std::isfinite(mean) || !(deviation >= 0.0) || !std::isfinite(deviation))
    return INVALID_PARAMETER;

  if(deviation == 0.0)
    return mean;

  const double first = 1.0 - random.uniform();
  const double second = random.uniform();
  const double normal = std::sqrt(-2.0 * std::log(first)) * std::cos(2.0 * std::numbers::pi * second);

  return mean + deviation * normal;
}

/// Выборка из логнормального распределения.
/// @param arguments Параметры нормального распределения для логарифма.
/// @param random Поток случайных чисел.
/// @return Выборка; NaN при недопустимых параметрах.
core::Value lognormalSample(const core::FunctionArguments arguments, common::Random& random)
{
  const core::Value normal = normalSample(arguments, random);

  if(std::isnan(std::get<double>(normal)))
    return INVALID_PARAMETER;

  return std::exp(std::get<double>(normal));
}

/// Выборка из экспоненциального распределения.
/// @param arguments Интенсивность lambda.
/// @param random Поток случайных чисел.
/// @return Выборка; NaN при недопустимой интенсивности.
core::Value exponentialSample(const core::FunctionArguments arguments, common::Random& random)
{
  assert(arguments.size() == 1u);

  const double rate = core::toReal(arguments[0]);

  if(!(rate > 0.0) || !std::isfinite(rate))
    return INVALID_PARAMETER;

  return -std::log(1.0 - random.uniform()) / rate;
}

/// Выборка из бета-распределения алгоритмом Джонка.
/// @param arguments Параметры alpha и beta.
/// @param random Поток случайных чисел.
/// @return Выборка из (0, 1); NaN при недопустимых параметрах.
core::Value betaSample(const core::FunctionArguments arguments, common::Random& random)
{
  assert(arguments.size() == 2u);

  const double alpha = core::toReal(arguments[0]);
  const double beta = core::toReal(arguments[1]);

  if(!(alpha > 0.0) || !(beta > 0.0) || !std::isfinite(alpha) || !std::isfinite(beta))
    return INVALID_PARAMETER;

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
