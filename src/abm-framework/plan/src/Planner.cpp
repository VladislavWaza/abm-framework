#include "plan/Planner.h"

#include <algorithm>
#include <string>
#include <utility>

#include <entt/entt.hpp>

#include "plan/Compiler.h"
#include "plan/Diagnostics.h"

namespace abm::plan
{

void Planner::addError(const std::string_view label, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Error, joinLabelAndText(label, text)});
}

void Planner::addWarning(const std::string_view label, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Warning, joinLabelAndText(label, text)});
}

void Planner::applyRandomToPlan(const std::map<std::string, abm::config::Value>& random, SimulationPlan& plan)
{
  constexpr std::string_view MASTER_SEED_KEY = "master_seed";

  for(const auto& [name, value] : random)
  {
    const std::string label = "random." + name;

    if(value.type() != abm::config::Value::Type::Integer)
    {
      addError(label, "ожидается целое");
      continue;
    }

    const std::int64_t seed = value.asInteger();

    if(seed < 0)
    {
      addError(label, "сид должен быть неотрицательным");
      continue;
    }

    if(name == MASTER_SEED_KEY)
    {
      plan.seed = static_cast<std::uint64_t>(seed);
      continue;
    }

    const std::optional<abm::common::RandomStream> stream = abm::common::parseRandomStream(name);

    if(!stream)
    {
      addError(label, "неизвестный поток");
      continue;
    }

    plan.streamSeeds[static_cast<std::size_t>(*stream)] = static_cast<std::uint64_t>(seed);
  }
}

void Planner::applyAgentsToPlan(const abm::config::AgentsConfig& agents, SimulationPlan& plan)
{
  if(agents.groups.empty())
  {
    plan.agentCount = agents.count;
    return;
  }

  if(agents.count != 0)
    addError("число агентов", "укажите count или groups, но не оба");

  std::vector<std::string> names;
  std::int64_t total = 0;

  for(std::size_t index = 0; index < agents.groups.size(); ++index)
  {
    const abm::config::AgentGroupConfig& group = agents.groups[index];
    const std::string label = "agents.groups[" + std::to_string(index) + ']';

    if(group.count <= 0)
      addError(label + ".count", "число агентов должно быть положительным");

    for(const std::string& name : names)
    {
      if(name == group.name)
      {
        addError(label + ".name", "имя группы уже занято");
        break;
      }
    }

    names.push_back(group.name);
    total += group.count;
  }

  // TODO(ABM_21): сохранить AgentGroupPlan и групповые bindings в SimulationPlan
  plan.agentCount = total;
}

void Planner::applyModelToPlan(const abm::config::SimulationConfig& config, const abm::core::ModelDescriptor& model,
                               const abm::core::DescriptorRegistry& descriptorsRegistry, SimulationPlan& plan)
{
  plan.components = model.components;
  plan.systems = model.systems;
  std::stable_sort(plan.systems.begin(), plan.systems.end(), abm::core::runsEarlier);
  plan.buffered = model.bufferedComponents;

  Compiler compiler{model.components, descriptorsRegistry, m_messages};

  for(const auto& [key, value] : config.model.params)
  {
    if(std::optional<Binding> binding = compiler.compileParam(key, value); binding)
      plan.bindings.push_back(std::move(*binding));
  }

  for(const abm::config::Metric& metric : config.metrics)
  {
    if(std::optional<MetricBinding> binding = compiler.compileMetric(metric); binding)
      plan.metrics.push_back(std::move(*binding));
  }
}

PlanResult Planner::build(const abm::config::SimulationConfig& config,
                          const abm::core::DescriptorRegistry& descriptorsRegistry)
{
  m_messages.clear();

  PlanResult result;

  SimulationPlan plan;
  plan.steps = config.time.steps;

  applyRandomToPlan(config.random, plan);
  applyAgentsToPlan(config.agents, plan);

  // TODO(ABM_18): разрешить network.type в NetworkDescriptor и сохранить в SimulationPlan
  if(config.output.format != "csv")
    addError("output.format", "поддерживается только csv");

  if(plan.agentCount < 1)
    addError("число агентов", "должно быть не меньше 1");

  if(plan.steps < 1)
    addError("число шагов", "должно быть не меньше 1");

  const abm::core::ModelDescriptor* model = descriptorsRegistry.getModelDescriptor(config.model.type);

  if(model == nullptr)
    addError("модель \"" + config.model.type + "\"", "не найдена");
  else
    applyModelToPlan(config, *model, descriptorsRegistry, plan);

  result.messages = std::move(m_messages);

  if(!result.hasErrors())
    result.plan = std::move(plan);

  return result;
}

} // namespace abm::plan
