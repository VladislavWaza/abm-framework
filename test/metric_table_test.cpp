#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "io/MetricTable.h"
#include "systems/MetricsCollector.h"

namespace
{

/// Биндинг метрики с колонкой и агрегацией.
abm::plan::MetricBinding metricBinding(const std::string& column, const std::string& aggregation)
{
  return abm::plan::MetricBinding{abm::core::FieldReference{}, column, aggregation,
                                  abm::core::AggregationDescriptor{}};
}

} // namespace

// значение метрики печатается кратчайшим представлением своего типа.
TEST(MetricTable, FormatsMetricValues)
{
  EXPECT_EQ("true", abm::io::formatMetric(abm::core::Value{true}));
  EXPECT_EQ("false", abm::io::formatMetric(abm::core::Value{false}));
  EXPECT_EQ("42", abm::io::formatMetric(abm::core::Value{std::int64_t{42}}));
  EXPECT_EQ("-7", abm::io::formatMetric(abm::core::Value{std::int64_t{-7}}));
  EXPECT_EQ("0.1", abm::io::formatMetric(abm::core::Value{0.1}));
  EXPECT_EQ("1", abm::io::formatMetric(abm::core::Value{1.0}));
}

// заголовок начинается с step и повторяет колонки плана по порядку.
TEST(MetricTable, BuildsHeaderFromPlan)
{
  abm::plan::SimulationPlan plan;
  plan.metrics.push_back(metricBinding("adopted", "count"));
  plan.metrics.push_back(metricBinding("fraction", "mean"));

  EXPECT_EQ((std::vector<std::string>{"step", "adopted", "fraction"}), abm::io::metricHeader(plan));
}

// строки покрывают все шаги; шаг без записей и пропущенная метрика дают пустую ячейку.
TEST(MetricTable, BuildsRowsIncludingEmptySteps)
{
  abm::plan::SimulationPlan plan;
  plan.metrics.push_back(metricBinding("adopted", "count"));
  plan.metrics.push_back(metricBinding("fraction", "mean"));

  abm::systems::MetricsCollector collector;
  collector.record(0, "adopted", std::int64_t{3});
  collector.record(0, "fraction", 0.5);
  collector.record(2, "adopted", std::int64_t{5});

  const std::vector<std::vector<std::string>> rows = abm::io::metricRows(plan, collector, 3);

  ASSERT_EQ(3u, rows.size());
  EXPECT_EQ((std::vector<std::string>{"0", "3", "0.5"}), rows[0]);
  EXPECT_EQ((std::vector<std::string>{"1", "", ""}), rows[1]);
  EXPECT_EQ((std::vector<std::string>{"2", "5", ""}), rows[2]);
}
