#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "expr/Expression.h"

namespace abm::expr
{

/// Преобразовать имя поля в ссылку на поле компонента.
using FieldResolver = std::function<std::optional<core::FieldReference>(std::string_view)>;

/// Итог разбора выражения.
struct ParseResult
{
  std::shared_ptr<const Expression> expression; ///< Готовое выражение при успешном разборе.
  std::string error;                            ///< Текст ошибки при неудаче.
}; // struct ParseResult

/// Разбор строки в выражение.
class ExpressionParser
{
public:
  /// Разобрать выражение.
  /// @param text Текст выражения.
  /// @param resolve Преобразование имени поля в ссылку.
  /// @return Выражение или текст ошибки.
  [[nodiscard]] static ParseResult parse(std::string_view text, const FieldResolver& resolve);
}; // class ExpressionParser

} // namespace abm::expr
