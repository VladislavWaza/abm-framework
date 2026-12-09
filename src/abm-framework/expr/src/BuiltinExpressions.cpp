#include "expr/BuiltinExpressions.h"

#include <algorithm>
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

/// Возвести значение в степень.
/// @param arguments Основание и показатель степени.
/// @return Степень в типе double; отрицательное основание с дробным показателем даёт NaN.
core::Value power(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 2u);

  return std::pow(core::toReal(arguments[0]), core::toReal(arguments[1]));
}

/// Извлечь квадратный корень.
/// @param arguments Подкоренное значение.
/// @return Корень в типе double; отрицательное значение даёт NaN.
core::Value squareRoot(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::sqrt(core::toReal(arguments.front()));
}

/// Вычислить натуральный логарифм.
/// @param arguments Значение.
/// @return Натуральный логарифм в типе double.
core::Value naturalLog(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::log(core::toReal(arguments.front()));
}

/// Вычислить логарифм по основанию.
/// @param arguments Значение и основание.
/// @return Логарифм в типе double; недопустимое основание даёт NaN.
core::Value logarithm(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 2u);

  const double value = core::toReal(arguments[0]);
  const double base = core::toReal(arguments[1]);

  if(!(base > 0.0) || base == 1.0 || !std::isfinite(base))
    return INVALID_PARAMETER;

  return std::log(value) / std::log(base);
}

/// Вычислить десятичный логарифм.
/// @param arguments Значение.
/// @return Десятичный логарифм в типе double.
core::Value decimalLog(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::log10(core::toReal(arguments.front()));
}

/// Вычислить двоичный логарифм.
/// @param arguments Значение.
/// @return Двоичный логарифм в типе double.
core::Value binaryLog(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::log2(core::toReal(arguments.front()));
}

/// Вычислить синус угла в радианах.
/// @param arguments Угол в радианах.
/// @return Синус в типе double.
core::Value sine(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::sin(core::toReal(arguments.front()));
}

/// Вычислить косинус угла в радианах.
/// @param arguments Угол в радианах.
/// @return Косинус в типе double.
core::Value cosine(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::cos(core::toReal(arguments.front()));
}

/// Вычислить экспоненту.
/// @param arguments Показатель степени.
/// @return Экспонента в типе double.
core::Value exponential(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return std::exp(core::toReal(arguments.front()));
}

/// Вычислить логистическую функцию.
/// @param arguments Аргумент.
/// @return Значение 1 / (1 + exp(-x)) в типе double.
core::Value logistic(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 1u);

  return 1.0 / (1.0 + std::exp(-core::toReal(arguments.front())));
}

/// Ограничить значение отрезком.
/// @param arguments Значение, нижняя и верхняя границы.
/// @return Значение в границах; целое, если все аргументы целые; NaN при недопустимых границах.
core::Value clampValue(const core::FunctionArguments arguments)
{
  assert(arguments.size() == 3u);

  const bool real = core::isReal(arguments[0]) || core::isReal(arguments[1]) || core::isReal(arguments[2]);

  if(real)
  {
    const double value = core::toReal(arguments[0]);
    const double lower = core::toReal(arguments[1]);
    const double upper = core::toReal(arguments[2]);

    if(!(lower <= upper))
      return INVALID_PARAMETER;

    return std::clamp(value, lower, upper);
  }

  const std::int64_t value = core::toInteger(arguments[0]);
  const std::int64_t lower = core::toInteger(arguments[1]);
  const std::int64_t upper = core::toInteger(arguments[2]);

  if(lower > upper)
    return INVALID_PARAMETER;

  return std::clamp(value, lower, upper);
}

/// Применить операцию округления к значению с заданным числом десятичных знаков.
/// @param arguments Значение и число десятичных знаков.
/// @param operation Операция округления.
/// @return Результат; NaN при нецелом или недопустимом числе знаков.
template<typename Operation>
core::Value scaledRounding(const core::FunctionArguments arguments, Operation operation)
{
  assert(arguments.size() == 2u);

  const double digits = core::toReal(arguments[1]);

  if(!std::isfinite(digits) || digits != std::trunc(digits) || digits < -308.0 || digits > 308.0)
    return INVALID_PARAMETER;

  const double factor = std::pow(10.0, digits);

  if(!std::isfinite(factor) || factor == 0.0)
    return INVALID_PARAMETER;

  return operation(core::toReal(arguments[0]) * factor) / factor;
}

/// Округлить значение до заданного числа десятичных знаков.
/// @param arguments Значение и число десятичных знаков.
/// @return Округлённое значение в типе double.
core::Value rounded(const core::FunctionArguments arguments)
{
  return scaledRounding(arguments, [](const double value) { return std::round(value); });
}

/// Округлить значение вниз до заданного числа десятичных знаков.
/// @param arguments Значение и число десятичных знаков.
/// @return Округлённое значение в типе double.
core::Value floored(const core::FunctionArguments arguments)
{
  return scaledRounding(arguments, [](const double value) { return std::floor(value); });
}

/// Округлить значение вверх до заданного числа десятичных знаков.
/// @param arguments Значение и число десятичных знаков.
/// @return Округлённое значение в типе double.
core::Value ceiled(const core::FunctionArguments arguments)
{
  return scaledRounding(arguments, [](const double value) { return std::ceil(value); });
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
  registry.registerFunctionDescriptor("pow", abm::core::FunctionDescriptor{2, &power});
  registry.registerFunctionDescriptor("sqrt", abm::core::FunctionDescriptor{1, &squareRoot});
  registry.registerFunctionDescriptor("ln", abm::core::FunctionDescriptor{1, &naturalLog});
  registry.registerFunctionDescriptor("log", abm::core::FunctionDescriptor{2, &logarithm});
  registry.registerFunctionDescriptor("log10", abm::core::FunctionDescriptor{1, &decimalLog});
  registry.registerFunctionDescriptor("log2", abm::core::FunctionDescriptor{1, &binaryLog});
  registry.registerFunctionDescriptor("sin", abm::core::FunctionDescriptor{1, &sine});
  registry.registerFunctionDescriptor("cos", abm::core::FunctionDescriptor{1, &cosine});
  registry.registerFunctionDescriptor("exp", abm::core::FunctionDescriptor{1, &exponential});
  registry.registerFunctionDescriptor("logistic", abm::core::FunctionDescriptor{1, &logistic});
  registry.registerFunctionDescriptor("clamp", abm::core::FunctionDescriptor{3, &clampValue});
  registry.registerFunctionDescriptor("round", abm::core::FunctionDescriptor{2, &rounded});
  registry.registerFunctionDescriptor("floor", abm::core::FunctionDescriptor{2, &floored});
  registry.registerFunctionDescriptor("ceil", abm::core::FunctionDescriptor{2, &ceiled});

  registry.registerDistributionDescriptor("uniform", abm::core::DistributionDescriptor{2, &uniformSample});
  registry.registerDistributionDescriptor("normal", abm::core::DistributionDescriptor{2, &normalSample});
  registry.registerDistributionDescriptor("lognormal", abm::core::DistributionDescriptor{2, &lognormalSample});
  registry.registerDistributionDescriptor("exponential", abm::core::DistributionDescriptor{1, &exponentialSample});
  registry.registerDistributionDescriptor("beta", abm::core::DistributionDescriptor{2, &betaSample});
}

} // namespace abm::expr
