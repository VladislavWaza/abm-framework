#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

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
#include "systems/MetricsCollector.h"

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

/// Спецификация параметра с правилом обновления и необязательным начальным значением.
abm::config::Value updateParam(std::string expression, std::optional<abm::config::Value> initial = std::nullopt)
{
  std::map<std::string, abm::config::Value> spec;
  spec["update"] = abm::config::Value{std::move(expression)};

  if(initial)
    spec["initial"] = std::move(*initial);

  return abm::config::Value{std::move(spec)};
}

/// Конфиг Басса со статическим распределением параметра p.
abm::config::SimulationConfig distributionConfig()
{
  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = std::string{"normal(0.5, 0.1)"};
  config.model.params["q"] = 0.0;
  config.agents.count = 10;

  return config;
}

/// Собрать значения параметра p у всех агентов после сборки мира.
std::vector<double> parameterValues(abm::config::SimulationConfig config)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  EXPECT_FALSE(result.hasErrors());

  std::vector<double> values;

  if(!result.plan)
    return values;

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);

  simulation.registry().view<abm::components::BassParams>().each(
    [&](const abm::components::BassParams& params)
    {
      values.push_back(params.p);
    });

  return values;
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

/// Итог прогона: значение p после последнего шага и ряд принявших по шагам.
struct RunOutcome
{
  double p{};                            ///< Значение динамического параметра после прогона.
  std::vector<std::int64_t> adopted;     ///< Число принявших на каждом шаге.
}; // struct RunOutcome

/// Прогнать Басса с тем же мастер-сидом, но своим сидом поведения.
/// @param behaviourSeed Абсолютный сид потока поведения.
/// @return Итог прогона или nullopt, если план не собрался.
std::optional<RunOutcome> runWithBehaviourSeed(const std::int64_t behaviourSeed)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = updateParam("0.3 + 0.001 * step");
  config.model.params["q"] = 0.0;
  config.agents.count = 200;
  config.time.steps = 5;
  config.random["behaviour"] = behaviourSeed;
  config.metrics.push_back(abm::config::Metric{.name = "adopted", .expression = "count(adopted)"});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  if(result.hasErrors() || !result.plan)
    return std::nullopt;

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  RunOutcome outcome;

  simulation.registry().view<abm::components::BassParams>().each(
    [&](const abm::components::BassParams& params)
    {
      outcome.p = params.p;
    });

  const auto& records = simulation.registry().ctx().get<abm::systems::MetricsCollector>().records();

  for(const abm::systems::MetricRecord& record : records)
    outcome.adopted.push_back(std::get<std::int64_t>(record.value));

  return outcome;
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
  config.model.params["p"] = updateParam("p + 0.1");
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
  config.model.params["p"] = updateParam("0.5");
  config.model.params["q"] = updateParam("p + 1");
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

// смена сида поведения меняет исходы модели, но не значения динамических параметров.
TEST(SimulationRunner, KeepsDynamicParametersWhenBehaviourSeedChanges)
{
  const std::optional<RunOutcome> first = runWithBehaviourSeed(1);
  const std::optional<RunOutcome> second = runWithBehaviourSeed(2);

  ASSERT_TRUE(first.has_value());
  ASSERT_TRUE(second.has_value());

  EXPECT_DOUBLE_EQ(0.304, first->p);
  EXPECT_DOUBLE_EQ(first->p, second->p);

  ASSERT_EQ(5u, first->adopted.size());
  ASSERT_EQ(5u, second->adopted.size());
  EXPECT_NE(first->adopted, second->adopted);
}

// функция и распределение вычисляются при сборке статического параметра.
TEST(SimulationRunner, EvaluatesCallsInStaticParameters)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = std::string{"abs(normal(-0.3, 0.0))"};
  config.agents.count = 3;

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);

  simulation.registry().view<abm::components::BassParams>().each(
    [](const abm::components::BassParams& params)
    {
      EXPECT_DOUBLE_EQ(0.3, params.p);
    });
}

// агрегат в dynamic-параметре видит всех агентов: q равен доле принявших.
TEST(SimulationRunner, EvaluatesAggregatesInDynamicExpressions)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["p"] = 1.0;
  config.model.params["q"] = updateParam("mean(adopted)");
  config.agents.count = 4;
  config.time.steps = 2;
  config.metrics.push_back(abm::config::Metric{.name = "fraction", .expression = "mean(adopted)"});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  double q = 0.0;

  simulation.registry().view<abm::components::BassParams>().each(
    [&](const abm::components::BassParams& params)
    {
      q = params.q;
    });

  EXPECT_DOUBLE_EQ(1.0, q);

  const auto& records = simulation.registry().ctx().get<abm::systems::MetricsCollector>().records();

  ASSERT_EQ(2u, records.size());
  EXPECT_DOUBLE_EQ(1.0, std::get<double>(records.front().value));
  EXPECT_DOUBLE_EQ(std::get<double>(records.back().value), q);
}

// dynamic-параметр стартует с initial до первого шага.
TEST(SimulationRunner, StartsDynamicFromInitialValue)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["q"] = updateParam("q + 0.1", abm::config::Value{0.5});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  double q = 0.0;

  simulation.registry().view<abm::components::BassParams>().each(
    [&](const abm::components::BassParams& params)
    {
      q = params.q;
    });

  EXPECT_DOUBLE_EQ(0.7, q);
}

// без initial dynamic-параметр стартует с нуля компонента.
TEST(SimulationRunner, StartsDynamicFromZeroWithoutInitial)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["q"] = updateParam("q + 0.1");

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  double q = 0.0;

  simulation.registry().view<abm::components::BassParams>().each(
    [&](const abm::components::BassParams& params)
    {
      q = params.q;
    });

  EXPECT_DOUBLE_EQ(0.2, q);
}

// static-распределение даёт агентам разные значения и воспроизводится по сиду.
TEST(SimulationRunner, SamplesStaticDistributionPerAgent)
{
  const std::vector<double> first = parameterValues(distributionConfig());
  const std::vector<double> second = parameterValues(distributionConfig());

  ASSERT_EQ(10u, first.size());
  EXPECT_EQ(first, second);
  EXPECT_NE(first.front(), first.back());

  abm::config::SimulationConfig other = distributionConfig();
  other.random["master_seed"] = std::int64_t{43};

  EXPECT_NE(first, parameterValues(other));
}

// initial-распределение применяется при сборке мира.
TEST(SimulationRunner, SamplesDistributionInitialValue)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassConfig();
  config.model.params["q"] = updateParam("q + 0.1", abm::config::Value{std::string{"normal(0.5, 0.0)"}});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  double q = 0.0;

  simulation.registry().view<abm::components::BassParams>().each(
    [&](const abm::components::BassParams& params)
    {
      q = params.q;
    });

  EXPECT_DOUBLE_EQ(0.7, q);
}
