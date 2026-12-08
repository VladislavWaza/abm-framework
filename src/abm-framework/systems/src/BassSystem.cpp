#include "systems/BassSystem.h"

#include <cstddef>
#include <optional>

#include "common/Random.h"
#include "components/BassParams.h"
#include "components/State.h"

namespace abm::systems
{

namespace
{

/// Доля принявших агентов — вход правила Басса, не метрика вывода.
/// @param registry Реестр симуляции.
/// @return Доля или nullopt, если агентов модели нет.
std::optional<double> adoptedShare(abm::core::registry& registry)
{
  auto agents = registry.view<abm::components::State, abm::components::BassParams>();
  agents.use<abm::components::State>();

  std::size_t agentCount = 0;
  std::size_t adoptedCount = 0;

  agents.each(
    [&](const abm::components::State& state, const abm::components::BassParams&)
    {
      ++agentCount;

      if(state.adopted)
        ++adoptedCount;
    });

  if(agentCount == 0)
    return std::nullopt;

  return static_cast<double>(adoptedCount) / static_cast<double>(agentCount);
}

} // namespace

void BassSystem::run(abm::core::registry& registry)
{
  const std::optional<double> share = adoptedShare(registry);

  if(!share)
    return;

  abm::common::Random& random = abm::common::randomOf(registry, abm::common::RandomStream::Behaviour);

  auto agents = registry.view<abm::components::State, abm::components::BassParams>();
  agents.use<abm::components::State>();

  agents.each(
    [&](abm::components::State& state, const abm::components::BassParams& params)
    {
      if(!state.adopted && random.bernoulli(params.p + params.q * *share))
        state.adopted = true;
    });
}

} // namespace abm::systems
