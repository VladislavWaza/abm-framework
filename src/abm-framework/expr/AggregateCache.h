#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <entt/entt.hpp>

#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "core/entity.h"

namespace abm::expr
{

/// Кэш агрегатов шага: агрегат считается один раз и переиспользуется всеми агентами.
class AggregateCache
{
public:
  /// Значение агрегата по полю на текущем шаге.
  /// @param registry Реестр мира.
  /// @param descriptor Как считать агрегат.
  /// @param field Поле, по которому считается.
  /// @param fieldType Тип поля для накопителя.
  /// @return Значение агрегата.
  core::Value aggregate(core::registry& registry, const core::AggregationDescriptor& descriptor,
                        const core::FieldReference& field, const entt::meta_type& fieldType);

private:
  /// Одна посчитанная агрегация.
  struct Entry
  {
    std::unique_ptr<core::Aggregation> (*create)(const entt::meta_type&); ///< Фабрика накопителя.
    entt::id_type component;                                              ///< Компонент поля.
    entt::id_type field;                                                  ///< Поле компонента.
    core::Value value;                                                    ///< Значение агрегата.
  }; // struct Entry

  std::int64_t m_step{-1};        ///< Шаг, для которого посчитаны значения.
  std::vector<Entry> m_entries;   ///< Значения агрегатов этого шага.
}; // class AggregateCache

} // namespace abm::expr
