#pragma once

#include <memory>
#include <vector>

#include "core/Phase.h"
#include "core/System.h"
#include "plan/SimulationPlan.h"

namespace abm::systems
{

/// Система сбора метрик плана.
class MetricsSystem final : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::Metrics; ///< Фаза сбора метрик.
  static constexpr int PRIORITY = 0;                                    ///< Порядок внутри фазы.

  /// Создать систему под набор метрик плана.
  /// @param metrics Метрики с уже разрешёнными фабриками агрегаций.
  explicit MetricsSystem(std::vector<abm::plan::MetricBinding> metrics);

  /// Собрать метрики текущего шага.
  /// @param registry Реестр симуляции.
  void run(abm::core::registry& registry) override;

private:
  struct MetricSlot
  {
    abm::plan::MetricBinding binding;                    ///< Что считать и куда писать.
    std::unique_ptr<abm::core::Aggregation> aggregation; ///< Накопитель метрики.
  }; // struct MetricSlot

  std::vector<MetricSlot> m_metrics; ///< Метрики плана.
}; // class MetricsSystem

} // namespace abm::systems
