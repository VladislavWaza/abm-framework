#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "common/Random.h"
#include "components/BassParams.h"
#include "components/State.h"
#include "config/ConfigTypes.h"
#include "core/DescriptorRegistry.h"
#include "core/entity.h"
#include "main/RegisterAll.h"
#include "plan/Planner.h"
#include "plan/SimulationPlan.h"
#include "sim/Runner.h"
#include "sim/Simulation.h"
#include "sim/SimulationBuilder.h"

namespace
{

/// Конфиг короткого прогона Басса.
abm::config::SimulationConfig bassConfig()
{
  abm::config::SimulationConfig config;
  config.model.type = "bass";
  config.model.params["p"] = 1.0;
  config.model.params["q"] = 0.0;
  config.agents.count = 3;
  config.time.steps = 2;
  config.random["master_seed"] = std::int64_t{7};
  config.output.format = "csv";
  config.output.path = "out.csv";
  return config;
}

/// Собрать спецификацию dynamic-параметра.
abm::config::Value dynamicParam(std::string expression)
{
  std::map<std::string, abm::config::Value> spec;
  spec["value"] = abm::config::Value{std::move(expression)};
  spec["mode"] = abm::config::Value{std::string{"dynamic"}};

  return abm::config::Value{std::move(spec)};
}

/// Сколько агентов в мире.
std::size_t agentCount(abm::core::registry& world)
{
  std::size_t count = 0;

  world.view<abm::components::State>().each(
    [&](const abm::components::State&)
    {
      ++count;
    });

  return count;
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

} // namespace

// сборка создаёт агентов, вставляет компоненты и применяет биндинги.
TEST(SimulationBuilder, BuildsAgentsAndAppliesBindings)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = 0.25;
  config.model.params["q"] = 0.5;
  config.agents.count = 4;
  config.time.steps = 3;
  config.random["master_seed"] = std::int64_t{42};

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::core::registry& world = simulation.registry();

  EXPECT_EQ(4u, agentCount(world));
  EXPECT_EQ(0u, adoptedCount(world));
  EXPECT_EQ(std::uint64_t{42}, abm::common::randomStreamsOf(world).seed());
  EXPECT_EQ(std::int64_t{3}, simulation.steps());
  EXPECT_EQ(1u, simulation.systems().size());

  world.view<abm::components::BassParams>().each(
    [](const abm::components::BassParams& params)
    {
      EXPECT_DOUBLE_EQ(0.25, params.p);
      EXPECT_DOUBLE_EQ(0.5, params.q);
    });
}

// цикл шагов исполняет системы плана; Басс доходит до агентов.
TEST(SimulationRunner, RunsBassForPlannedSteps)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(bassConfig(), descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  EXPECT_EQ(3u, adoptedCount(simulation.registry()));
}

// dynamic-параметр обновляется на каждом шаге.
TEST(SimulationRunner, UpdatesDynamicParameterEachStep)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = dynamicParam("p + 0.1");
  config.model.params["q"] = 0.0;
  config.agents.count = 1;
  config.time.steps = 2;

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  simulation.registry().view<abm::components::BassParams>().each(
    [](const abm::components::BassParams& params)
    {
      EXPECT_DOUBLE_EQ(0.2, params.p);
    });
}

// несколько dynamic-параметров вычисляются по старому снимку.
TEST(SimulationRunner, UpdatesDynamicParametersFromSnapshot)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = dynamicParam("0.5");
  config.model.params["q"] = dynamicParam("p + 1");
  config.agents.count = 1;
  config.time.steps = 1;

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  simulation.registry().view<abm::components::BassParams>().each(
    [](const abm::components::BassParams& params)
    {
      EXPECT_DOUBLE_EQ(0.5, params.p);
      EXPECT_DOUBLE_EQ(1.0, params.q);
    });
}
