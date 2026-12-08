#include "sim/SimulationBuilder.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "common/Random.h"
#include "expr/AggregateCache.h"
#include "expr/RuntimeContext.h"
#include "systems/DynamicParamsSystem.h"
#include "systems/MetricsCollector.h"
#include "systems/MetricsSystem.h"

namespace abm::sim
{

namespace
{

/// Применить static-биндинги плана ко всем агентам.
/// @param registry Реестр мира.
/// @param plan План с биндингами.
/// @param agents Агенты, созданные по плану.
void applyStaticBindings(abm::core::registry& registry, const abm::plan::SimulationPlan& plan,
                         const std::vector<abm::core::entity>& agents)
{
  for(const abm::plan::Binding& binding : plan.bindings)
  {
    if(binding.mode != abm::plan::BindingMode::Static)
      continue;

    auto* storage = registry.storage(binding.component);
    assert(storage != nullptr);

    for(const abm::core::entity agent : agents)
    {
      abm::expr::RuntimeContext context{
        registry, agent, abm::common::randomOf(registry, abm::common::RandomStream::StaticParameters)};
      const abm::core::Value value = binding.expression->evaluate(context);

      void* instance = storage->value(agent);
      assert(instance != nullptr);
      assert(binding.write != nullptr);

      binding.write(instance, value);
    }
  }
}

/// Применить начальные значения dynamic-биндингов до первого шага.
/// @param registry Реестр мира.
/// @param plan План с биндингами.
/// @param agents Агенты, созданные по плану.
void applyInitialBindings(abm::core::registry& registry, const abm::plan::SimulationPlan& plan,
                          const std::vector<abm::core::entity>& agents)
{
  for(const abm::plan::Binding& binding : plan.bindings)
  {
    if(binding.mode != abm::plan::BindingMode::Dynamic || binding.initial == nullptr)
      continue;

    auto* storage = registry.storage(binding.component);
    assert(storage != nullptr);

    for(const abm::core::entity agent : agents)
    {
      abm::expr::RuntimeContext context{
        registry, agent, abm::common::randomOf(registry, abm::common::RandomStream::StaticParameters)};
      const abm::core::Value value = binding.initial->evaluate(context);

      void* instance = storage->value(agent);
      assert(instance != nullptr);
      assert(binding.write != nullptr);

      binding.write(instance, value);
    }
  }
}

/// Поставить систему в список по её месту в шаге.
/// @param systems Готовые системы; порядок совпадает с places.
/// @param places Места систем; обновляется вместе с systems.
/// @param place Место добавляемой системы.
/// @param system Система для добавления.
/// TODO: заменить фиксированный порядок (phase, priority) на сортировку по зависимостям,
/// когда для систем появится граф зависимостей.
void insertSystem(std::vector<std::unique_ptr<abm::core::System>>& systems,
                  std::vector<abm::core::SystemDescriptor>& places,
                  const abm::core::SystemDescriptor& place,
                  std::unique_ptr<abm::core::System> system)
{
  const auto position = std::find_if(places.begin(), places.end(),
                                     [&](const abm::core::SystemDescriptor& existing)
                                     {
                                       return abm::core::runsEarlier(place, existing);
                                     });

  const auto index = static_cast<std::size_t>(position - places.begin());

  places.insert(places.begin() + static_cast<std::ptrdiff_t>(index), place);
  systems.insert(systems.begin() + static_cast<std::ptrdiff_t>(index), std::move(system));
}

} // namespace

// TODO(ABM_18): построение сети
Simulation SimulationBuilder::build(const abm::plan::SimulationPlan& plan) const
{
  abm::core::registry registry;
  abm::common::seedRandomStreams(registry, plan.seed, plan.streamSeeds);
  registry.ctx().emplace<abm::systems::MetricsCollector>();
  registry.ctx().emplace<abm::expr::AggregateCache>();

  // TODO(ABM_21): применить группы из плана в построении симуляции
  std::vector<abm::core::entity> agents;
  agents.reserve(static_cast<std::size_t>(plan.agentCount));

  for(std::int64_t index = 0; index < plan.agentCount; ++index)
  {
    const abm::core::entity agent = registry.create();
    agents.push_back(agent);

    for(const abm::core::ComponentDescriptor& component : plan.components)
      component.emplace(registry, agent);
  }

  applyStaticBindings(registry, plan, agents);
  applyInitialBindings(registry, plan, agents);

  std::vector<abm::plan::Binding> dynamicBindings;

  for(const abm::plan::Binding& binding : plan.bindings)
  {
    if(binding.mode == abm::plan::BindingMode::Dynamic)
      dynamicBindings.push_back(binding);
  }

  std::vector<abm::core::SystemDescriptor> systemPlaces = plan.systems;
  std::vector<std::unique_ptr<abm::core::System>> systems;
  systems.reserve(plan.systems.size() + (dynamicBindings.empty() ? 0u : 1u) +
                  (plan.metrics.empty() ? 0u : 1u));

  for(const abm::core::SystemDescriptor& descriptor : plan.systems)
  {
    assert(descriptor.create != nullptr);
    systems.push_back(descriptor.create());
  }

  if(!dynamicBindings.empty())
  {
    const abm::core::SystemDescriptor dynamicPlace{
      .name = "dynamic_params",
      .phase = abm::systems::DynamicParamsSystem::PHASE,
      .priority = abm::systems::DynamicParamsSystem::PRIORITY,
      .create = nullptr,
    };

    insertSystem(systems, systemPlaces, dynamicPlace,
                 std::make_unique<abm::systems::DynamicParamsSystem>(std::move(dynamicBindings)));
  }

  if(!plan.metrics.empty())
  {
    const abm::core::SystemDescriptor metricsPlace{
      .name = "metrics",
      .phase = abm::systems::MetricsSystem::PHASE,
      .priority = abm::systems::MetricsSystem::PRIORITY,
      .create = nullptr,
    };

    insertSystem(systems, systemPlaces, metricsPlace,
                 std::make_unique<abm::systems::MetricsSystem>(plan.metrics));
  }

  return Simulation{std::move(registry), std::move(systems), plan.steps};
}

} // namespace abm::sim
