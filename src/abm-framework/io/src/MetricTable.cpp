#include "io/MetricTable.h"

#include <charconv>
#include <map>
#include <system_error>
#include <utility>

namespace abm::io
{

std::string formatMetric(const abm::core::Value& value)
{
  if(const auto* flag = std::get_if<bool>(&value); flag != nullptr)
    return *flag ? "true" : "false";

  if(const auto* integer = std::get_if<std::int64_t>(&value); integer != nullptr)
    return std::to_string(*integer);

  char buffer[64];
  const double real = std::get<double>(value);
  const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer), real);

  if(result.ec != std::errc{})
    return {};

  return std::string{buffer, result.ptr};
}

std::vector<std::string> metricHeader(const abm::plan::SimulationPlan& plan)
{
  std::vector<std::string> header;
  header.reserve(plan.metrics.size() + 1);
  header.emplace_back("step");

  for(const abm::plan::MetricBinding& metric : plan.metrics)
    header.push_back(metric.column);

  return header;
}

std::vector<std::vector<std::string>> metricRows(const abm::plan::SimulationPlan& plan,
                                                 const abm::systems::MetricsCollector& collector,
                                                 const std::int64_t steps)
{
  using MetricValues = std::map<std::string, abm::core::Value>;
  using MetricsByStep = std::map<std::int64_t, MetricValues>;

  MetricsByStep metricsByStep;

  for(const abm::systems::MetricRecord& record : collector.records())
    metricsByStep[record.step][record.column] = record.value;

  std::vector<std::vector<std::string>> rows;
  rows.reserve(static_cast<std::size_t>(steps));

  for(std::int64_t step = 0; step < steps; ++step)
  {
    std::vector<std::string> row;
    row.reserve(plan.metrics.size() + 1);
    row.push_back(std::to_string(step));

    const auto stepValues = metricsByStep.find(step);

    for(const abm::plan::MetricBinding& metric : plan.metrics)
    {
      if(stepValues == metricsByStep.end())
      {
        row.emplace_back();
        continue;
      }

      const auto value = stepValues->second.find(metric.column);
      row.push_back(value == stepValues->second.end() ? std::string{} : formatMetric(value->second));
    }

    rows.push_back(std::move(row));
  }

  return rows;
}

} // namespace abm::io
