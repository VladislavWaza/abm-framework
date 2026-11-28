#include "sim/SimulationBuilder.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "common/Random.h"
#include "core/Reflection.h"

namespace abm::sim
{

namespace
{

/// Применить биндинги плана ко всем агентам.
/// @param registry Реестр мира.
/// @param plan План с биндингами.
/// @param agents Агенты, созданные по плану.
void applyBindings(abm::core::registry& registry, const abm::plan::SimulationPlan& plan,
                   const std::vector<abm::core::entity>& agents)
{
  for(const abm::plan::Binding& binding : plan.bindings)
  {
    auto* storage = registry.storage(binding.component);
    assert(storage != nullptr);

    const entt::meta_type componentType = entt::resolve(binding.component);

    for(const abm::core::entity agent : agents)
    {
      void* instance = storage->value(agent);
      assert(instance != nullptr);

      entt::meta_any component = componentType.from_void(instance);
      const bool written = abm::core::metaSet(component, binding.field, binding.value);
      assert(written);
      static_cast<void>(written);
    }
  }
}

} // namespace

Simulation SimulationBuilder::build(const abm::plan::SimulationPlan& plan) const
{
  abm::core::registry registry;
  abm::common::seedRandom(registry, plan.seed);

  std::vector<abm::core::entity> agents;
  agents.reserve(static_cast<std::size_t>(plan.agentCount));

  for(std::int64_t index = 0; index < plan.agentCount; ++index)
  {
    const abm::core::entity agent = registry.create();
    agents.push_back(agent);

    for(const abm::core::ComponentDescriptor& component : plan.components)
      component.emplace(registry, agent);
  }

  applyBindings(registry, plan, agents);

  std::vector<std::unique_ptr<abm::core::System>> systems;
  systems.reserve(plan.systems.size());

  for(const abm::core::SystemDescriptor& descriptor : plan.systems)
  {
    assert(descriptor.create != nullptr);
    systems.push_back(descriptor.create());
  }

  return Simulation{std::move(registry), std::move(systems), plan.steps};
}

} // namespace abm::sim
