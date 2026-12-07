#pragma once

#include <cstdint>

#include "core/Descriptors.h"
#include "core/Reflection.h"

namespace abm::expr
{

/// Доступ к данным, необходимым для вычисления выражения.
class EvalContext
{
public:
  virtual ~EvalContext() = default;

  /// Прочитать поле агента.
  /// @param field Поле компонента.
  /// @return Текущее значение поля.
  [[nodiscard]] virtual core::Value field(const core::FieldReference& field) const = 0;

  /// Номер текущего шага.
  /// @return Номер шага, начиная с нуля.
  [[nodiscard]] virtual std::int64_t step() const = 0;
}; // class EvalContext

} // namespace abm::expr
