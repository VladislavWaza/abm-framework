#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <entt/entt.hpp>

#include "common/Log.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"

namespace abm::plan
{

/// Параметр модели, разрешённый в поле компонента.
struct Binding : abm::core::FieldReference
{
  entt::meta_any value; ///< Значение точного типа поля.
}; // struct Binding

/// Метрика, разрешённая в поле компонента.
struct MetricBinding : abm::core::FieldReference
{
  std::string column;                                     ///< Имя колонки в выводе.
  std::string aggregation;                                ///< Имя агрегации.
  abm::core::AggregationDescriptor aggregationDescriptor; ///< Фабрика накопителя.
}; // struct MetricBinding

/// Что нужно построить и выполнить для этой симуляции.
struct SimulationPlan
{
  std::int64_t agentCount{};                              ///< Число агентов.
  std::int64_t steps{};                                   ///< Число шагов.
  std::uint64_t seed{};                                   ///< Сид генератора случайных чисел.
  std::vector<abm::core::ComponentDescriptor> components; ///< Компоненты к вставке.
  std::vector<abm::core::SystemDescriptor> systems;       ///< Системы в порядке выполнения.
  std::vector<entt::id_type> buffered;                    ///< Компоненты с двойным буфером.
  std::vector<Binding> bindings;                          ///< Значения параметров по полям.
  std::vector<MetricBinding> metrics;                     ///< Метрики вывода.
}; // struct SimulationPlan

/// Итог планирования.
struct PlanResult
{
  std::optional<SimulationPlan> plan;         ///< Заполнен только при отсутствии ошибок.
  std::vector<abm::common::Message> messages; ///< Сообщения в порядке обхода.

  /// Есть ли среди сообщений ошибка.
  bool hasErrors() const;
}; // struct PlanResult

} // namespace abm::plan
