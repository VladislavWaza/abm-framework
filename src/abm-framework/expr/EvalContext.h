#pragma once

#include <cstdint>

#include <entt/entt.hpp>

#include "core/Descriptors.h"
#include "core/Reflection.h"

namespace abm::common
{
class Random;
} // namespace abm::common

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

  /// Агрегация по полю всех агентов.
  /// @param descriptor Как считать агрегат.
  /// @param field Поле, по которому считается.
  /// @param fieldType Тип поля для накопителя.
  /// @return Значение агрегата.
  [[nodiscard]] virtual core::Value aggregate(const core::AggregationDescriptor& descriptor,
                                              const core::FieldReference& field,
                                              const entt::meta_type& fieldType) const = 0;

  /// Поток случайных чисел выражения.
  /// @return Поток или nullptr, если вычисление без случайности (константное выражение).
  [[nodiscard]] virtual abm::common::Random* rng() = 0;
}; // class EvalContext

} // namespace abm::expr
