#include <cstddef>
#include <cstdint>
#include <variant>

#include <gtest/gtest.h>

#include "config/ConfigTypes.h"
#include "core/DescriptorRegistry.h"
#include "main/RegisterAll.h"
#include "plan/Planner.h"
#include "plan/SimulationPlan.h"
#include "sim/Runner.h"
#include "sim/Simulation.h"
#include "sim/SimulationBuilder.h"
#include "systems/MetricsCollector.h"

namespace
{

/// Конфиг короткого прогона Басса с метрикой доли принявших.
abm::config::SimulationConfig bassMetricsConfig()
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
  config.metrics.push_back(abm::config::Metric{
    .name = "fraction",
    .expression = "mean(adopted)",
  });
  return config;
}

} // namespace

// система метрик складывает значение плановой метрики на каждом шаге.
TEST(MetricsSystem, RecordsPlannedMetricForEachStep)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(bassMetricsConfig(), descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  const auto& records = simulation.registry().ctx().get<abm::systems::MetricsCollector>().records();

  ASSERT_EQ(2u, records.size());

  EXPECT_EQ(std::int64_t{0}, records[0].step);
  EXPECT_EQ("fraction", records[0].column);
  EXPECT_DOUBLE_EQ(1.0, std::get<double>(records[0].value));

  EXPECT_EQ(std::int64_t{1}, records[1].step);
  EXPECT_EQ("fraction", records[1].column);
  EXPECT_DOUBLE_EQ(1.0, std::get<double>(records[1].value));
}

// две метрики пишутся в порядке плана, а агрегация сбрасывается между шагами.
TEST(MetricsSystem, ResetsAggregationsBetweenSteps)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassMetricsConfig();
  config.model.params["p"] = 0.3;
  config.agents.count = 10;
  config.time.steps = 3;
  config.metrics.clear();
  config.metrics.push_back(abm::config::Metric{.name = "adopted", .expression = "count(adopted)"});
  config.metrics.push_back(abm::config::Metric{.name = "fraction", .expression = "mean(adopted)"});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  const auto& records = simulation.registry().ctx().get<abm::systems::MetricsCollector>().records();

  ASSERT_EQ(6u, records.size());

  std::int64_t previousAdopted = 0;

  for(std::int64_t step = 0; step < 3; ++step)
  {
    const auto& count = records[static_cast<std::size_t>(step * 2)];
    const auto& mean = records[static_cast<std::size_t>(step * 2 + 1)];

    EXPECT_EQ(step, count.step);
    EXPECT_EQ("adopted", count.column);
    EXPECT_EQ("fraction", mean.column);

    const std::int64_t adopted = std::get<std::int64_t>(count.value);
    EXPECT_GE(adopted, previousAdopted);
    EXPECT_DOUBLE_EQ(static_cast<double>(adopted) / 10.0, std::get<double>(mean.value));
    previousAdopted = adopted;
  }
}

// метрика может использовать step и чистую функцию.
TEST(MetricsSystem, EvaluatesStepAndFunctionMetrics)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::config::SimulationConfig config = bassMetricsConfig();
  config.metrics.clear();
  config.metrics.push_back(abm::config::Metric{.name = "step_index", .expression = "step"});
  config.metrics.push_back(abm::config::Metric{.name = "half", .expression = "abs(-0.5)"});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, descriptors);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*result.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  const auto& records = simulation.registry().ctx().get<abm::systems::MetricsCollector>().records();

  ASSERT_EQ(4u, records.size());

  EXPECT_EQ(std::int64_t{0}, std::get<std::int64_t>(records[0].value));
  EXPECT_DOUBLE_EQ(0.5, std::get<double>(records[1].value));
  EXPECT_EQ(std::int64_t{1}, std::get<std::int64_t>(records[2].value));
  EXPECT_DOUBLE_EQ(0.5, std::get<double>(records[3].value));
}
