#pragma once

#include <vector>

#include "core/Phase.h"
#include "core/System.h"
#include "plan/SimulationPlan.h"

namespace abm::systems
{

/// Система метрик: вычисляет выражения метрик один раз за шаг.
class MetricsSystem final : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::Metrics; ///< Фаза сбора метрик.
  static constexpr int PRIORITY = 0;                                    ///< Порядок внутри фазы.

  /// Создать систему под набор метрик плана.
  /// @param metrics Метрики с вычисляемыми выражениями.
  explicit MetricsSystem(std::vector<abm::plan::MetricBinding> metrics);

  /// Собрать метрики текущего шага.
  /// @param registry Реестр симуляции.
  void run(abm::core::registry& registry) override;

private:
  std::vector<abm::plan::MetricBinding> m_metrics; ///< Метрики плана.
}; // class MetricsSystem

} // namespace abm::systems
