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

/// Агрегаты шага: значение по паре «агрегат + поле» считается один раз и переиспользуется.
/// @note Значение — снимок на момент первого обращения в шаге. Смена шага и явный
/// invalidate() сбрасывают значения и накопители; записи при этом сохраняются.
class AggregationService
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

  /// Забыть значения и сбросить накопители, не меняя шаг.
  void invalidate();

private:
  /// Одна пара «агрегат + поле».
  struct Entry
  {
    std::unique_ptr<core::Aggregation> (*create)(const entt::meta_type&); ///< Фабрика накопителя.
    entt::id_type component;                                              ///< Компонент поля.
    entt::id_type field;                                                  ///< Поле компонента.
    std::unique_ptr<core::Aggregation> accumulator;                       ///< Накопитель между шагами.
    core::Value value;                                                    ///< Значение агрегата.
    bool valid{false};                                                    ///< Посчитано ли значение.
  }; // struct Entry

  /// Найти запись по ключу или добавить новую.
  Entry& entryFor(const core::AggregationDescriptor& descriptor, const core::FieldReference& field);

  std::int64_t m_step{-1};      ///< Шаг, для которого посчитаны значения.
  std::vector<Entry> m_entries; ///< Агрегаты в порядке первого обращения.
}; // class AggregationService

} // namespace abm::expr
