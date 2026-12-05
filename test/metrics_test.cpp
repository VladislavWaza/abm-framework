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
  config.seed = 7;
  config.output.format = "csv";
  config.output.path = "out.csv";
  config.metrics.push_back(abm::config::Metric{
    .name = "fraction",
    .type = "mean",
    .param = "adopted",
  });
  return config;
}

} // namespace

/// @brief Система метрик складывает значение плановой метрики на каждом шаге.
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
