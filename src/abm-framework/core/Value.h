#pragma once

#include <cmath>
#include <cstdint>
#include <type_traits>
#include <variant>

namespace abm::core
{

/// Значение поля, параметра или метрики.
using Value = std::variant<bool, std::int64_t, double>;

/// Является ли значение дробным.
/// @param value Значение поля.
/// @return true, если значение хранится как double.
[[nodiscard]] inline bool isReal(const Value& value)
{
  return std::holds_alternative<double>(value);
}

/// Есть ли у значения ненулевая дробная часть.
/// @param value Значение поля.
/// @return true только для дробного значения с отброшенной дробью.
[[nodiscard]] inline bool hasFraction(const Value& value)
{
  const auto* real = std::get_if<double>(&value);
  return real != nullptr && *real != std::trunc(*real);
}

/// Привести значение к дробному.
/// @param value Значение поля.
/// @return Дробное значение; логическое даёт 0.0 или 1.0.
[[nodiscard]] inline double toReal(const Value& value)
{
  return std::visit([](const auto item) { return static_cast<double>(item); }, value);
}

/// Привести значение к целому.
/// @param value Значение поля.
/// @return Целое значение; дробная часть отбрасывается.
/// @note Для дробного значения вне диапазона int64 поведение не определено,
/// диапазон проверяет вызывающий.
[[nodiscard]] inline std::int64_t toInteger(const Value& value)
{
  return std::visit([](const auto item) { return static_cast<std::int64_t>(item); }, value);
}

/// Привести значение к логическому.
/// @param value Значение поля.
/// @return Истинно всё, что не ноль.
[[nodiscard]] inline bool toBoolean(const Value& value)
{
  return std::visit([](const auto item) { return static_cast<bool>(item); }, value);
}

/// Привести значение к арифметическому типу T.
/// @param value Значение поля.
/// @return Значение в типе T: bool через toBoolean, целое через toInteger, дробное через toReal.
template<typename T>
[[nodiscard]] inline T toArithmetic(const Value& value)
{
  static_assert(std::is_arithmetic_v<T>, "toArithmetic требует арифметический тип");

  if constexpr(std::is_same_v<T, bool>)
    return toBoolean(value);
  else if constexpr(std::is_integral_v<T>)
    return static_cast<T>(toInteger(value));
  else
    return static_cast<T>(toReal(value));
}

} // namespace abm::core
