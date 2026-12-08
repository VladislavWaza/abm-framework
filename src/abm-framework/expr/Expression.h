#pragma once

#include <memory>

#include "expr/EvalContext.h"

namespace abm::plan
{
class Planner;
} // namespace abm::plan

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

  /// Вычислить выражение без контекста.
  /// @return Значение константного выражения.
  /// @note Допустимо только для выражений без полей, step, агрегатов и распределений.
  [[nodiscard]] core::Value evaluate() const;

  /// Вычислить выражение.
  /// @param context Контекст вычисления; распределения используют его поток.
  /// @return Значение выражения.
  [[nodiscard]] core::Value evaluate(EvalContext& context) const;

  /// Использует ли выражение поля агента.
  [[nodiscard]] bool usesFields() const;
  /// Использует ли выражение номер шага.
  [[nodiscard]] bool usesStep() const;
  /// Содержит ли выражение вызов функции, распределения или агрегации.
  [[nodiscard]] bool usesCalls() const;
  /// Использует ли выражение распределение.
  [[nodiscard]] bool usesDistributions() const;
  /// Использует ли выражение агрегацию по полю.
  [[nodiscard]] bool usesAggregates() const;

  /// Корень синтаксического дерева.
  /// @return Дерево, по которому построено выражение.
  [[nodiscard]] const Node& root() const;

  /// Создать выражение-константу.
  /// @param value Значение константы.
  /// @return Выражение, не зависящее от контекста.
  [[nodiscard]] static std::shared_ptr<const Expression> literal(core::Value value);

private:
  explicit Expression(std::shared_ptr<const Node> root);

  /// Построить выражение из дерева с разрешёнными вызовами.
  /// @param root Корень скомпилированного дерева.
  /// @return Выражение над этим деревом.
  /// @note Вызовы по имени должны быть уже заменены на узлы Function/Distribution/Aggregate.
  [[nodiscard]] static std::shared_ptr<const Expression> fromNode(std::shared_ptr<const Node> root);

  std::shared_ptr<const Node> m_root;
  bool m_usesFields{false};
  bool m_usesStep{false};
  bool m_usesCalls{false};
  bool m_usesDistributions{false};
  bool m_usesAggregates{false};

  friend class ExpressionParser;
  friend class abm::plan::Planner;
}; // class Expression

} // namespace abm::expr
