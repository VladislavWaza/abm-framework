#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "common/Random.h"
#include "components/BassParams.h"
#include "components/State.h"
#include "core/Descriptors.h"
#include "core/entity.h"
#include "systems/BassSystem.h"

namespace
{

/// Добавить агента модели Басса.
void addAgent(abm::core::registry& world, const bool adopted, const double p, const double q)
{
  const abm::core::entity agent = world.create();

  world.emplace<abm::components::State>(agent, abm::components::State{adopted});
  world.emplace<abm::components::BassParams>(agent, abm::components::BassParams{p, q});
}

/// Сколько агентов уже приняли.
std::size_t adoptedCount(abm::core::registry& world)
{
  std::size_t count = 0;

  world.view<abm::components::State>().each(
    [&](const abm::components::State& state)
    {
      if(state.adopted)
        ++count;
    });

  return count;
}

/// Выполнить шаги и вернуть ряд числа принявших.
std::vector<std::size_t> runSteps(abm::core::registry& world, const int steps)
{
  abm::systems::BassSystem system;
  std::vector<std::size_t> series;
  series.reserve(static_cast<std::size_t>(steps));

  for(int step = 0; step < steps; ++step)
  {
    system.run(world);
    series.push_back(adoptedCount(world));
  }

  return series;
}

} // namespace

// при нулевой вероятности агенты не принимают.
TEST(BassSystem, DoesNotAdoptWhenProbabilityIsZero)
{
  abm::core::registry world;

  for(int index = 0; index < 10; ++index)
    addAgent(world, false, 0.0, 1.0);

  abm::common::seedRandomStreams(world, 42);

  abm::systems::BassSystem system;
  system.run(world);

  EXPECT_EQ(0u, adoptedCount(world));
}

// при единичной вероятности принимают все.
TEST(BassSystem, AdoptsEverybodyWhenProbabilityIsOne)
{
  abm::core::registry world;

  for(int index = 0; index < 10; ++index)
    addAgent(world, false, 1.0, 0.0);

  abm::common::seedRandomStreams(world, 42);

  abm::systems::BassSystem system;
  system.run(world);

  EXPECT_EQ(10u, adoptedCount(world));
}

// доля считается по всем агентам модели, а не по непринявшим.
TEST(BassSystem, UsesGlobalAdoptedShare)
{
  abm::core::registry world;

  addAgent(world, true, 0.75, 1.0);

  for(int index = 0; index < 3; ++index)
    addAgent(world, false, 0.75, 1.0);

  abm::common::seedRandomStreams(world, 42);

  abm::systems::BassSystem system;
  system.run(world);

  EXPECT_EQ(4u, adoptedCount(world));
}

// одинаковый сид даёт одинаковый ряд при одинаковом начальном состоянии.
TEST(BassSystem, ProducesSameSeriesForSameSeed)
{
  abm::core::registry first;
  abm::core::registry second;

  for(int index = 0; index < 50; ++index)
  {
    addAgent(first, index == 0, 0.1, 0.4);
    addAgent(second, index == 0, 0.1, 0.4);
  }

  abm::common::seedRandomStreams(first, 7);
  abm::common::seedRandomStreams(second, 7);

  EXPECT_EQ(runSteps(first, 10), runSteps(second, 10));
}

// уже принявшие агенты не меняются при повторном шаге.
TEST(BassSystem, KeepsAdoptedAgents)
{
  abm::core::registry world;

  for(int index = 0; index < 10; ++index)
    addAgent(world, true, 1.0, 1.0);

  abm::common::seedRandomStreams(world, 42);

  abm::systems::BassSystem system;
  system.run(world);

  EXPECT_EQ(10u, adoptedCount(world));
}
