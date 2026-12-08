#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <entt/entt.hpp>

#include "common/Log.h"
#include "common/Random.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "expr/Expression.h"

namespace abm::plan
{

/// Режим вычисления параметра.
enum class BindingMode
{
  Static, ///< Вычислить один раз при сборке.
  Dynamic ///< Вычислять на каждом шаге.
}; // enum class BindingMode

/// Параметр модели, разрешённый в поле компонента.
struct Binding : abm::core::FieldReference
{
  std::shared_ptr<const abm::expr::Expression> expression; ///< Выражение параметра.
  std::shared_ptr<const abm::expr::Expression> initial;    ///< Начальное значение dynamic-поля; nullptr — поле не трогается.
  BindingMode mode{BindingMode::Static};                   ///< Режим вычисления.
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
  std::uint64_t seed{};                                   ///< Мастер-сид прогона.
  abm::common::StreamSeedOverrides streamSeeds;           ///< Сиды потоков, заданные явно.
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
