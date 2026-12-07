#pragma once

#include "core/entity.h"
#include "expr/EvalContext.h"

namespace abm::expr
{

/// Контекст выражения, читающий поля из реестра для конкретного агента.
class RuntimeContext final : public EvalContext
{
public:
  /// Создать контекст для агента.
  /// @param registry Реестр мира.
  /// @param agent Агент, от имени которого вычисляется выражение.
  RuntimeContext(core::registry& registry, core::entity agent);

  /// Прочитать поле агента.
  /// @param field Поле компонента.
  /// @return Текущее значение поля.
  [[nodiscard]] core::Value field(const core::FieldReference& field) const override;

  /// Номер текущего шага.
  /// @return Номер шага из ресурса Step.
  [[nodiscard]] std::int64_t step() const override;

private:
  core::registry& m_registry; ///< Реестр мира.
  core::entity m_agent;       ///< Агент, чьи поля читаются.
}; // class RuntimeContext

} // namespace abm::expr
