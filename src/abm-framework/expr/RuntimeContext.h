#pragma once

#include <cstdint>

#include "core/entity.h"
#include "expr/EvalContext.h"

namespace abm::common
{
class Random;
} // namespace abm::common

namespace abm::expr
{

/// Контекст выражения, читающий поля из реестра для конкретного агента.
class RuntimeContext final : public EvalContext
{
public:
  /// Создать контекст для агента.
  /// @param registry Реестр мира.
  /// @param agent Агент, от имени которого вычисляется выражение.
  /// @param random Поток случайных чисел выражения.
  RuntimeContext(core::registry& registry, core::entity agent, common::Random& random);

  /// Прочитать поле агента.
  /// @param field Поле компонента.
  /// @return Текущее значение поля.
  [[nodiscard]] core::Value field(const core::FieldReference& field) const override;

  /// Номер текущего шага.
  /// @return Номер шага из ресурса Step.
  [[nodiscard]] std::int64_t step() const override;

  /// Агрегация по полю всех агентов.
  /// @param descriptor Как считать агрегат.
  /// @param field Поле, по которому считается.
  /// @param fieldType Тип поля для накопителя.
  /// @return Значение агрегата.
  [[nodiscard]] core::Value aggregate(const core::AggregationDescriptor& descriptor,
                                      const core::FieldReference& field,
                                      const entt::meta_type& fieldType) const override;

  /// Поток случайных чисел выражения.
  /// @return Поток, переданный при создании контекста.
  [[nodiscard]] common::Random* rng() override;

private:
  core::registry& m_registry; ///< Реестр мира.
  core::entity m_agent;       ///< Агент, чьи поля читаются.
  common::Random& m_random;   ///< Поток случайных чисел выражения.
}; // class RuntimeContext

} // namespace abm::expr
