#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "expr/ExpressionNode.h"

namespace abm::expr
{

/// Преобразовать имя поля в ссылку на поле компонента.
using FieldResolver = std::function<std::optional<core::FieldReference>(std::string_view)>;

/// Итог разрешения вызова.
struct CallResolution
{
  std::optional<CallPayload> payload; ///< Разрешённый вызов; пусто при ошибке.
  std::string error;                  ///< Текст ошибки разрешения.
}; // struct CallResolution

/// Преобразовать имя вызова и его аргументы в разрешённый вызов.
using CallResolver =
  std::function<CallResolution(std::string_view, const std::vector<std::shared_ptr<const Expression::Node>>&)>;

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
  /// @param resolveField Преобразование имени поля в ссылку.
  /// @param resolveCall Преобразование имени вызова в разрешённый вызов.
  /// @return Выражение или текст ошибки.
  [[nodiscard]] static ParseResult parse(std::string_view text, const FieldResolver& resolveField,
                                         const CallResolver& resolveCall);
}; // class ExpressionParser

} // namespace abm::expr
