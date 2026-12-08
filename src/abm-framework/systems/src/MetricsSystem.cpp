#include "systems/MetricsSystem.h"

#include <cassert>
#include <memory>
#include <utility>

#include "core/Step.h"
#include "expr/AggregationService.h"
#include "expr/StepContext.h"
#include "systems/MetricsCollector.h"

namespace abm::systems
{

MetricsSystem::MetricsSystem(std::vector<abm::plan::MetricBinding> metrics)
  : m_metrics{std::move(metrics)}
{
}

void MetricsSystem::run(abm::core::registry& registry)
{
  MetricsCollector& collector = registry.ctx().get<MetricsCollector>();
  const abm::core::Step& step = registry.ctx().get<abm::core::Step>();

  // Метрика читает состояние после решений шага: сбрасываем значения, посчитанные выражениями
  // параметров до них. Накопители при этом сохраняются.
  registry.ctx().get<std::shared_ptr<abm::expr::AggregationService>>()->invalidate();

  abm::expr::StepContext context{registry};

  for(const abm::plan::MetricBinding& metric : m_metrics)
    collector.record(step.value, metric.column, metric.expression->evaluate(context));
}

} // namespace abm::systems
