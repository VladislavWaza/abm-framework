#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include "common/Log.h"
#include "config/ConfigLoader.h"
#include "core/DescriptorRegistry.h"
#include "io/CsvWriter.h"
#include "main/RegisterAll.h"
#include "plan/Planner.h"
#include "plan/SimulationPlan.h"
#include "sim/Runner.h"
#include "sim/Simulation.h"
#include "sim/SimulationBuilder.h"
#include "systems/MetricsCollector.h"

namespace
{

/// Напечатать сообщения в stderr.
/// @param messages Сообщения в порядке обхода.
void printMessages(const std::vector<abm::common::Message>& messages)
{
  for(const abm::common::Message& message : messages)
    std::cerr << abm::common::levelName(message.level) << ": " << message.text << '\n';
}

/// Превратить значение метрики в строку CSV.
/// @param value Значение метрики.
/// @return Кратчайшее числовое представление без потери точности.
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

/// Собрать заголовок CSV из плана.
/// @param plan План симуляции.
/// @return Колонка step и метрики в порядке плана.
std::vector<std::string> metricHeader(const abm::plan::SimulationPlan& plan)
{
  std::vector<std::string> header;
  header.reserve(plan.metrics.size() + 1);
  header.emplace_back("step");

  for(const abm::plan::MetricBinding& metric : plan.metrics)
    header.push_back(metric.column);

  return header;
}

/// Собрать строки CSV из накопленных метрик.
/// @param plan План симуляции.
/// @param collector Накопленные метрики.
/// @param steps Число шагов прогона.
/// @return Строки за все шаги, включая шаги без метрик.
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

} // namespace

int main(int argc, char** argv)
{
  if(argc != 2)
  {
    std::cerr << "usage: abm-sim <config.yaml>\n";
    return EXIT_FAILURE;
  }

  abm::config::ConfigLoader loader;
  const abm::config::LoadResult loaded = loader.loadFile(argv[1]);

  printMessages(loaded.messages);

  if(loaded.hasErrors() || !loaded.config)
    return EXIT_FAILURE;

  const abm::config::SimulationConfig& config = *loaded.config;

  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::plan::Planner planner;
  const abm::plan::PlanResult planned = planner.build(config, descriptors);

  printMessages(planned.messages);

  if(planned.hasErrors() || !planned.plan)
    return EXIT_FAILURE;

  abm::sim::Simulation simulation = abm::sim::SimulationBuilder{}.build(*planned.plan);
  abm::sim::Runner runner;
  runner.run(simulation);

  const abm::systems::MetricsCollector& collector =
    simulation.registry().ctx().get<abm::systems::MetricsCollector>();

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error =
    writer.write(config.output.path, metricHeader(*planned.plan),
                 metricRows(*planned.plan, collector, simulation.steps()));

  if(error)
  {
    printMessages({*error});
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
