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

/// Параметр модели, разрешённый в поле компонента.
struct Binding : abm::core::FieldReference
{
  std::shared_ptr<const abm::expr::Expression> initial; ///< Начальное значение; nullptr — поле не трогается.
  std::shared_ptr<const abm::expr::Expression> update;  ///< Правило обновления на шаге; nullptr — параметр постоянный.
}; // struct Binding

/// Метрика вывода: выражение над полями всех агентов.
struct MetricBinding
{
  std::string column;                                     ///< Имя колонки в выводе.
  std::shared_ptr<const abm::expr::Expression> expression; ///< Что считать на шаге.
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
