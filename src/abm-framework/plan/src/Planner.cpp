#include "plan/Planner.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include "core/Reflection.h"

namespace abm::plan
{

namespace
{

/// Собрать сообщение из пути по конфигу и текста.
std::string joinPathAndText(const std::string_view path, const std::string_view text)
{
  return path.empty() ? std::string{text} : std::string{path} + ": " + std::string{text};
}

/// Помещается ли целое в поле заданной разрядности и знаковости.
bool fitsIntegral(const std::int64_t value, const entt::meta_type& fieldType)
{
  const int bits = static_cast<int>(fieldType.size_of()) * 8;

  if(!fieldType.is_signed())
    return value >= 0 && (bits >= 64 || static_cast<std::uint64_t>(value) < (std::uint64_t{1} << bits));

  if(bits >= 64)
    return true;

  const std::int64_t limit = std::int64_t{1} << (bits - 1);
  return value >= -limit && value < limit;
}

} // namespace

void Planner::addError(const std::string_view path, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Error, joinPathAndText(path, text)});
}

void Planner::addWarning(const std::string_view path, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Warning, joinPathAndText(path, text)});
}

std::optional<Planner::FieldMatch> Planner::findField(const std::string_view path, const entt::id_type fieldId,
                                                      const std::vector<abm::core::ComponentDescriptor>& components)
{
  std::vector<FieldMatch> matches;

  for(const abm::core::ComponentDescriptor& component : components)
  {
    const entt::meta_type type = entt::resolve(component.id);
    const entt::meta_data field = type.data(fieldId);

    if(field)
      matches.push_back(FieldMatch{.component = component.id, .field = field});
  }

  if(matches.empty())
  {
    addError(path, "нет поля с таким именем у компонентов модели");
    return std::nullopt;
  }

  if(matches.size() > 1u)
  {
    std::string names;

    for(const FieldMatch& match : matches)
    {
      if(!names.empty())
        names += ", ";

      names.append(entt::resolve(match.component).info().name());
    }

    addError(path, "поле есть у нескольких компонентов: " + names);
    return std::nullopt;
  }

  return matches.front();
}

bool Planner::convertToField(const abm::config::Value& source, const std::string_view path,
                             const entt::meta_type& fieldType, entt::meta_any& out)
{
  if(source.type() == abm::config::Value::Type::Text)
  {
    addError(path, "значения-выражения пока не поддерживаются");
    return false;
  }

  std::optional<entt::meta_any> converted;

  if(fieldType.info() == entt::type_id<bool>())
  {
    if(const std::optional<bool> value = source.toBoolean(); value)
      converted = entt::meta_any{*value};
  }
  else if(fieldType.is_integral())
  {
    if(const std::optional<std::int64_t> value = source.toInteger(); value && fitsIntegral(*value, fieldType))
    {
      if(source.isFractional())
        addWarning(path, "дробная часть отброшена");

      converted = entt::meta_any{*value};
    }
  }
  else if(fieldType.is_arithmetic())
  {
    if(const std::optional<double> value = source.toReal(); value)
      converted = entt::meta_any{*value};
  }
  else
  {
    addError(path, "тип поля не поддерживается конфигом");
    return false;
  }

  if(!converted || !converted->allow_cast(fieldType))
  {
    addError(path, "значение несовместимо с типом поля");
    return false;
  }

  out = std::move(*converted);
  return true;
}

std::optional<Binding> Planner::resolveBinding(const std::string_view key, const abm::config::Value& value,
                                               const std::vector<abm::core::ComponentDescriptor>& components)
{
  const entt::id_type fieldId = entt::hashed_string::value(key.data(), key.size());
  const std::string path = "model.params." + std::string{key};
  const std::optional<FieldMatch> match = findField(path, fieldId, components);

  if(!match)
    return std::nullopt;

  if(match->field.is_const())
  {
    addError(path, "поле неизменяемое");
    return std::nullopt;
  }

  if(!abm::core::canWrite(match->field))
  {
    addError(path, "поле не параметризуется");
    return std::nullopt;
  }

  entt::meta_any converted;

  if(!convertToField(value, path, match->field.type(), converted))
    return std::nullopt;

  return Binding{.component = match->component, .field = fieldId, .value = std::move(converted)};
}

std::optional<MetricBinding> Planner::resolveMetric(const abm::config::Metric& metric, const std::size_t index,
                                                    const std::vector<abm::core::ComponentDescriptor>& components,
                                                    const abm::core::DescriptorRegistry& descriptorsRegistry)
{
  const std::string path = "metrics[" + std::to_string(index) + ']';

  if(!descriptorsRegistry.containsAggregation(metric.aggregation.type))
  {
    addError(path + ".type", "неизвестная агрегация: " + metric.aggregation.type);
    return std::nullopt;
  }

  const auto field = metric.aggregation.params.find("field"); // TODO ABM_9

  if(field == metric.aggregation.params.end() || field->second.type() != abm::config::Value::Type::Text ||
     field->second.asText().empty())
  {
    addError(path + ".params.field", "укажите имя поля компонента");
    return std::nullopt;
  }

  const std::string& fieldName = field->second.asText();
  const entt::id_type fieldId = entt::hashed_string::value(fieldName.data(), fieldName.size());
  const std::string fieldPath = path + ".params.field";
  const std::optional<FieldMatch> match = findField(fieldPath, fieldId, components);

  if(!match)
    return std::nullopt;

  if(!abm::core::canRead(match->field))
  {
    addError(fieldPath, "поле не читается");
    return std::nullopt;
  }

  return MetricBinding{.column = metric.name,
                       .aggregation = metric.aggregation.type,
                       .component = match->component,
                       .field = fieldId};
}

void Planner::applyModelToPlan(const abm::config::SimulationConfig& config, const abm::core::ModelDescriptor& model,
                               const abm::core::DescriptorRegistry& descriptorsRegistry, SimulationPlan& plan)
{
  plan.components = model.components;
  plan.systems = model.systems;
  std::stable_sort(plan.systems.begin(), plan.systems.end(), abm::core::runsEarlier);
  plan.buffered = model.bufferedComponents;

  for(const auto& [key, value] : config.model.params)
  {
    if(std::optional<Binding> binding = resolveBinding(key, value, model.components); binding)
      plan.bindings.push_back(std::move(*binding));
  }

  for(std::size_t index = 0; index < config.metrics.size(); ++index)
  {
    auto metric = resolveMetric(config.metrics[index], index, model.components, descriptorsRegistry);

    if(metric)
      plan.metrics.push_back(std::move(*metric));
  }
}

PlanResult Planner::build(const abm::config::SimulationConfig& config,
                          const abm::core::DescriptorRegistry& descriptorsRegistry)
{
  m_messages.clear();

  PlanResult result;

  SimulationPlan plan;
  plan.agentCount = config.agents.count;
  plan.steps = config.time.steps;

  if(plan.agentCount < 1)
    addError("agents.count", "должно быть не меньше 1");

  if(plan.steps < 1)
    addError("time.steps", "должно быть не меньше 1");

  const abm::core::ModelDescriptor* model = descriptorsRegistry.getModelDescriptor(config.model.type);

  if(model == nullptr)
    addError("model.type", "неизвестная модель: " + config.model.type);
  else
    applyModelToPlan(config, *model, descriptorsRegistry, plan);

  result.messages = std::move(m_messages);

  if(!result.hasErrors())
    result.plan = std::move(plan);

  return result;
}

} // namespace abm::plan
