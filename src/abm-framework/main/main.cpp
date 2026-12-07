#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common/Log.h"
#include "config/ConfigLoader.h"
#include "core/DescriptorRegistry.h"
#include "io/CsvWriter.h"
#include "io/MetricTable.h"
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
    writer.write(config.output.path, abm::io::metricHeader(*planned.plan),
                 abm::io::metricRows(*planned.plan, collector, simulation.steps()));

  if(error)
  {
    printMessages({*error});
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
