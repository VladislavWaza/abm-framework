#pragma once

#include <memory>

#include "expr/EvalContext.h"

namespace abm::expr
{

/// Готовое к вычислению выражение над контекстом.
class Expression
{
public:
  struct Node;

  ~Expression() = default;

  Expression(const Expression&) = default;
  Expression& operator=(const Expression&) = default;

  /// Вычислить выражение.
  /// @param context Контекст вычисления.
  /// @return Значение выражения.
  [[nodiscard]] core::Value evaluate(const EvalContext& context) const;

  /// Использует ли выражение поля агента.
  [[nodiscard]] bool usesFields() const;
  /// Использует ли выражение номер шага.
  [[nodiscard]] bool usesStep() const;
  /// Содержит ли выражение вызов функции.
  [[nodiscard]] bool usesCalls() const;

  /// Создать выражение-константу.
  /// @param value Значение константы.
  /// @return Выражение, не зависящее от контекста.
  [[nodiscard]] static std::shared_ptr<const Expression> literal(core::Value value);

private:
  Expression(std::shared_ptr<const Node> root, bool usesFields, bool usesStep, bool usesCalls);

  std::shared_ptr<const Node> m_root;
  bool m_usesFields{false};
  bool m_usesStep{false};
  bool m_usesCalls{false};

  friend class ExpressionParser;
}; // class Expression

} // namespace abm::expr
