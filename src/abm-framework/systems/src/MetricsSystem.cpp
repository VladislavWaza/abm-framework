#include "systems/MetricsSystem.h"

#include <cassert>
#include <utility>

#include "core/Reflection.h"
#include "core/Step.h"
#include "systems/MetricsCollector.h"

namespace abm::systems
{

MetricsSystem::MetricsSystem(std::vector<abm::plan::MetricBinding> metrics)
{
  m_metrics.reserve(metrics.size());

  for(abm::plan::MetricBinding& binding : metrics)
  {
    const entt::meta_data field = entt::resolve(binding.component).data(binding.field);
    assert(field);
    assert(binding.aggregationDescriptor.create != nullptr);

    auto aggregation = binding.aggregationDescriptor.create(field.type());
    assert(aggregation);

    m_metrics.push_back(MetricSlot{std::move(binding), std::move(aggregation)});
  }
}

void MetricsSystem::run(abm::core::registry& registry)
{
  MetricsCollector& collector = registry.ctx().get<MetricsCollector>();
  const abm::core::Step& step = registry.ctx().get<abm::core::Step>();

  for(MetricSlot& slot : m_metrics)
  {
    slot.aggregation->reset();

    auto* storage = registry.storage(slot.binding.component);
    assert(storage != nullptr);

    const auto componentType = entt::resolve(slot.binding.component);

    for(const abm::core::entity agent : *storage)
    {
      void* instance = storage->value(agent);
      assert(instance != nullptr);

      entt::meta_any component = componentType.from_void(instance);
      slot.aggregation->add(abm::core::metaGet(component, slot.binding.field));
    }

    collector.record(step.value, slot.binding.column, slot.aggregation->result());
  }
}

} // namespace abm::systems
