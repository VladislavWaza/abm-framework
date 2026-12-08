#pragma once

#include <cstdint>

#include "core/entity.h"
#include "expr/EvalContext.h"

namespace abm::expr
{

/// Контекст выражения, вычисляемого для шага без конкретного агента (метрики).
class StepContext final : public EvalContext
{
public:
  /// Создать контекст шага.
  /// @param registry Реестр мира.
  explicit StepContext(core::registry& registry);

  /// Поля агента в контексте шага недоступны.
  /// @param field Поле компонента.
  /// @return Не возвращает значение: такое выражение не проходит планирование.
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

  /// Распределения в метриках недоступны.
  /// @return nullptr: случайность в метрике не проходит планирование.
  [[nodiscard]] common::Random* rng() override;

private:
  core::registry& m_registry; ///< Реестр мира.
}; // class StepContext

} // namespace abm::expr
