#include "plan/Planner.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include "core/Reflection.h"
#include "core/Value.h"
#include "expr/ExpressionParser.h"

namespace abm::plan
{

namespace
{

/// Собрать сообщение из сущности и текста.
std::string joinLabelAndText(const std::string_view label, const std::string_view text)
{
  return label.empty() ? std::string{text} : std::string{label} + ": " + std::string{text};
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

/// Преобразовать скаляр конфига в значение выражения.
/// @param source Значение из конфига.
/// @return Значение или nullopt для не-скаляра.
std::optional<core::Value> coreValue(const abm::config::Value& source)
{
  switch(source.type())
  {
    case abm::config::Value::Type::Boolean:
      return core::Value{source.asBoolean()};
    case abm::config::Value::Type::Integer:
      return core::Value{source.asInteger()};
    case abm::config::Value::Type::Real:
      return core::Value{source.asReal()};
    default:
      return std::nullopt;
  }
}

} // namespace

void Planner::addError(const std::string_view label, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Error, joinLabelAndText(label, text)});
}

void Planner::addWarning(const std::string_view label, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Warning, joinLabelAndText(label, text)});
}

std::vector<abm::core::FieldReference> Planner::findFieldReferences(
  const std::string_view fieldName, const std::vector<abm::core::ComponentDescriptor>& components) const
{
  const entt::id_type fieldId = entt::hashed_string::value(fieldName.data(), fieldName.size());
  std::vector<abm::core::FieldReference> matches;

  for(const abm::core::ComponentDescriptor& component : components)
  {
    const entt::meta_data data = entt::resolve(component.id).data(fieldId);

    if(data)
    {
      const abm::core::FieldAccessor accessor = abm::core::accessorOf(data);

      matches.push_back(abm::core::FieldReference{
        .component = component.id,
        .field = fieldId,
        .read = accessor.read,
        .write = accessor.write,
      });
    }
  }

  return matches;
}

std::optional<abm::core::FieldReference> Planner::resolveFieldReference(
  const std::string_view label, const std::string_view fieldName,
  const std::vector<abm::core::ComponentDescriptor>& components)
{
  const std::vector<abm::core::FieldReference> matches = findFieldReferences(fieldName, components);

  if(matches.empty())
  {
    addError(label, "поле \"" + std::string{fieldName} + "\" не найдено у компонентов модели");
    return std::nullopt;
  }

  if(matches.size() > 1u)
  {
    std::string names;

    for(const abm::core::FieldReference& match : matches)
    {
      if(!names.empty())
        names += ", ";

      names.append(entt::resolve(match.component).info().name());
    }

    addError(label, "поле \"" + std::string{fieldName} + "\" есть у нескольких компонентов: " + names);
    return std::nullopt;
  }

  return matches.front();
}

bool Planner::convertToField(const abm::core::Value& source, const std::string_view label,
                             const entt::meta_type& fieldType, abm::core::Value& out)
{
  const double real = abm::core::toReal(source);

  if(fieldType.info() == entt::type_id<bool>())
  {
    if(real != 0.0 && real != 1.0)
    {
      addError(label, "значение несовместимо с логическим полем");
      return false;
    }

    out = real == 1.0;
    return true;
  }

  if(fieldType.is_integral())
  {
    if(abm::core::isReal(source))
    {
      if(!std::isfinite(real) ||
         real < static_cast<double>(std::numeric_limits<std::int64_t>::min()) ||
         real >= static_cast<double>(std::numeric_limits<std::int64_t>::max()))
      {
        addError(label, "значение вне диапазона целого поля");
        return false;
      }

      if(abm::core::hasFraction(source))
        addWarning(label, "дробная часть отброшена");
    }

    const std::int64_t value = abm::core::toInteger(source);

    if(!fitsIntegral(value, fieldType))
    {
      addError(label, "значение вне диапазона целого поля");
      return false;
    }

    out = value;
    return true;
  }

  if(fieldType.is_arithmetic())
  {
    out = real;
    return true;
  }

  addError(label, "тип поля не поддерживается конфигом");
  return false;
}

std::optional<Planner::ParsedParam> Planner::parseParamSpec(const abm::config::Value& source,
                                                            const std::string_view label)
{
  if(source.type() != abm::config::Value::Type::Map)
    return ParsedParam{source, BindingMode::Static, std::nullopt};

  const auto& spec = source.asMap();
  const auto valueIt = spec.find("value");
  const auto modeIt = spec.find("mode");
  const auto initialIt = spec.find("initial");

  for(const auto& field : spec)
  {
    if(field.first != "value" && field.first != "mode" && field.first != "initial")
      addError(std::string{label} + '.' + field.first, "неизвестный ключ (ожидаются: value, mode, initial)");
  }

  if(valueIt == spec.end())
  {
    addError(label, "ожидается value");
    return std::nullopt;
  }

  BindingMode mode = BindingMode::Static;

  if(modeIt != spec.end())
  {
    if(modeIt->second.type() != abm::config::Value::Type::Text)
    {
      addError(std::string{label} + ".mode", "ожидается static или dynamic");
      return std::nullopt;
    }

    if(modeIt->second.asText() == "dynamic")
      mode = BindingMode::Dynamic;
    else if(modeIt->second.asText() != "static")
    {
      addError(std::string{label} + ".mode", "ожидается static или dynamic");
      return std::nullopt;
    }
  }

  if(initialIt != spec.end() && mode != BindingMode::Dynamic)
  {
    addError(std::string{label} + ".initial", "initial допустим только для dynamic");
    return std::nullopt;
  }

  ParsedParam parsed{valueIt->second, mode, std::nullopt};

  if(initialIt != spec.end())
    parsed.initial = initialIt->second;

  return parsed;
}

std::optional<abm::core::FieldReference>
Planner::resolveWritableField(const std::string_view key, const std::string_view label,
                              const std::vector<abm::core::ComponentDescriptor>& components)
{
  const std::optional<abm::core::FieldReference> match = resolveFieldReference(label, key, components);

  if(!match)
    return std::nullopt;

  const entt::meta_data field = entt::resolve(match->component).data(match->field);

  if(field.is_const())
  {
    addError(label, "поле неизменяемое");
    return std::nullopt;
  }

  if(match->write == nullptr)
  {
    addError(label, "поле не параметризуется");
    return std::nullopt;
  }

  return match;
}

std::optional<Binding>
Planner::makeBinding(const abm::core::FieldReference& field, const entt::meta_type& fieldType,
                     const abm::config::Value& source, const std::string_view label,
                     const std::vector<abm::core::ComponentDescriptor>& components,
                     const abm::core::DescriptorRegistry& descriptors)
{
  const std::optional<ParsedParam> spec = parseParamSpec(source, label);

  if(!spec)
    return std::nullopt;

  std::shared_ptr<const abm::expr::Expression> expression;

  if(spec->value.type() == abm::config::Value::Type::Text)
  {
    const abm::expr::ParseResult parsed = abm::expr::ExpressionParser::parse(
      spec->value.asText(), [&](const std::string_view name)
      {
        const auto matches = findFieldReferences(name, components);
        return matches.size() == 1u && matches.front().read != nullptr
                 ? std::optional<abm::core::FieldReference>{matches.front()}
                 : std::nullopt;
      });

    if(!parsed.expression)
    {
      addError(label, parsed.error);
      return std::nullopt;
    }

    const std::shared_ptr<const abm::expr::Expression::Node> root =
      compileNode(parsed.expression->root(), descriptors, components, label);

    if(!root)
      return std::nullopt;

    expression = abm::expr::Expression::fromNode(root);
  }
  else
  {
    const std::optional<abm::core::Value> scalar = coreValue(spec->value);

    if(!scalar)
    {
      addError(label, "ожидается скаляр или строка-выражение");
      return std::nullopt;
    }

    abm::core::Value converted;

    if(!convertToField(*scalar, label, fieldType, converted))
      return std::nullopt;

    expression = abm::expr::Expression::literal(converted);
  }

  std::shared_ptr<const abm::expr::Expression> initial;

  if(spec->initial)
  {
    const std::optional<std::shared_ptr<const abm::expr::Expression>> compiled =
      makeInitial(*spec->initial, fieldType, label, components, descriptors);

    if(!compiled)
      return std::nullopt;

    initial = *compiled;
  }

  return Binding{field, expression, initial, spec->mode};
}

std::optional<std::shared_ptr<const abm::expr::Expression>>
Planner::makeInitial(const abm::config::Value& source, const entt::meta_type& fieldType,
                     const std::string_view label, const std::vector<abm::core::ComponentDescriptor>& components,
                     const abm::core::DescriptorRegistry& descriptors)
{
  const std::string initialLabel = std::string{label} + ".initial";

  if(source.type() != abm::config::Value::Type::Text)
  {
    const std::optional<abm::core::Value> scalar = coreValue(source);

    if(!scalar)
    {
      addError(initialLabel, "ожидается скаляр или строка-выражение");
      return std::nullopt;
    }

    abm::core::Value converted;

    if(!convertToField(*scalar, initialLabel, fieldType, converted))
      return std::nullopt;

    return abm::expr::Expression::literal(converted);
  }

  const abm::expr::ParseResult parsed =
    abm::expr::ExpressionParser::parse(source.asText(), [](const std::string_view) { return std::nullopt; });

  if(!parsed.expression)
  {
    addError(initialLabel, parsed.error);
    return std::nullopt;
  }

  const std::shared_ptr<const abm::expr::Expression::Node> root =
    compileNode(parsed.expression->root(), descriptors, components, initialLabel);

  if(!root)
    return std::nullopt;

  std::shared_ptr<const abm::expr::Expression> compiled = abm::expr::Expression::fromNode(root);

  if(compiled->usesFields() || compiled->usesStep())
  {
    addError(initialLabel, "начальное значение не может использовать поля или step");
    return std::nullopt;
  }

  if(compiled->usesAggregates())
  {
    addError(initialLabel, "начальное значение не может использовать агрегаты");
    return std::nullopt;
  }

  if(!compiled->usesDistributions())
  {
    abm::core::Value converted;

    if(!convertToField(compiled->evaluate(), initialLabel, fieldType, converted))
      return std::nullopt;

    compiled = abm::expr::Expression::literal(converted);
  }

  return compiled;
}

std::shared_ptr<const abm::expr::Expression::Node>
Planner::compileNode(const abm::expr::Expression::Node& node, const abm::core::DescriptorRegistry& descriptors,
                     const std::vector<abm::core::ComponentDescriptor>& components, const std::string_view label)
{
  using Node = abm::expr::Expression::Node;

  auto compiled = std::make_shared<Node>();
  compiled->type = node.type;
  compiled->literal = node.literal;
  compiled->field = node.field;
  compiled->op = node.op;

  const auto compileArguments = [&](Node& target)
  {
    for(const std::shared_ptr<const Node>& argument : node.args)
    {
      std::shared_ptr<const Node> child = compileNode(*argument, descriptors, components, label);

      if(!child)
        return false;

      target.args.push_back(std::move(child));
    }

    return true;
  };

  if(node.type != Node::Type::Call)
    return compileArguments(*compiled) ? compiled : nullptr;

  const abm::core::AggregationDescriptor* aggregate = descriptors.getAggregationDescriptor(node.name);
  const abm::core::FunctionDescriptor* function = descriptors.getFunctionDescriptor(node.name);
  const abm::core::DistributionDescriptor* distribution = descriptors.getDistributionDescriptor(node.name);

  const bool singleField = node.args.size() == 1u && node.args.front()->type == Node::Type::Field;

  if(aggregate != nullptr && singleField)
  {
    const abm::core::FieldReference& field = node.args.front()->field;

    if(field.read == nullptr)
    {
      addError(label, "поле агрегации не читается");
      return nullptr;
    }

    const entt::meta_data data = entt::resolve(field.component).data(field.field);

    compiled->type = Node::Type::Aggregate;
    compiled->call = Node::AggregateCall{*aggregate, field, data.type()};
    return compiled;
  }

  if(function != nullptr && distribution != nullptr)
  {
    addError(label, "имя \"" + node.name + "\" объявлено и функцией, и распределением");
    return nullptr;
  }

  if(function != nullptr && function->arity == node.args.size())
  {
    if(!compileArguments(*compiled))
      return nullptr;

    compiled->type = Node::Type::Function;
    compiled->call = *function;
    return compiled;
  }

  if(distribution != nullptr && distribution->arity == node.args.size())
  {
    if(!compileArguments(*compiled))
      return nullptr;

    compiled->type = Node::Type::Distribution;
    compiled->call = *distribution;
    return compiled;
  }

  if(aggregate != nullptr)
  {
    addError(label, "агрегация \"" + node.name + "\" ожидает одно поле");
    return nullptr;
  }

  if(function != nullptr)
  {
    addError(label, "функция \"" + node.name + "\" ожидает " + std::to_string(function->arity) + " аргументов");
    return nullptr;
  }

  if(distribution != nullptr)
  {
    addError(label,
             "распределение \"" + node.name + "\" ожидает " + std::to_string(distribution->arity) + " аргументов");
    return nullptr;
  }

  addError(label, "неизвестная функция или распределение: " + node.name);
  return nullptr;
}

std::optional<Binding>
Planner::evaluateStaticBinding(Binding binding, const entt::meta_type& fieldType, const std::string_view label)
{
  if(binding.expression->usesAggregates())
  {
    addError(label, "static-выражение не может использовать агрегаты");
    return std::nullopt;
  }

  if(binding.expression->usesFields() || binding.expression->usesStep())
  {
    addError(label, "static-выражение не может использовать поля или step");
    return std::nullopt;
  }

  if(binding.expression->usesDistributions())
    return binding;

  abm::core::Value converted;

  if(!convertToField(binding.expression->evaluate(), label, fieldType, converted))
    return std::nullopt;

  binding.expression = abm::expr::Expression::literal(converted);
  return binding;
}

std::optional<Binding> Planner::resolveBinding(const std::string_view key, const abm::config::Value& value,
                                               const std::vector<abm::core::ComponentDescriptor>& components,
                                               const abm::core::DescriptorRegistry& descriptors)
{
  const std::string label = "параметр \"" + std::string{key} + "\"";

  const std::optional<abm::core::FieldReference> target = resolveWritableField(key, label, components);

  if(!target)
    return std::nullopt;

  const entt::meta_type fieldType = entt::resolve(target->component).data(target->field).type();

  std::optional<Binding> binding = makeBinding(*target, fieldType, value, label, components, descriptors);

  if(!binding)
    return std::nullopt;

  if(binding->mode == BindingMode::Static)
    return evaluateStaticBinding(std::move(*binding), fieldType, label);

  return binding;
}

std::optional<MetricBinding>
Planner::resolveMetric(const abm::config::Metric& metric,
                       const std::vector<abm::core::ComponentDescriptor>& components,
                       const abm::core::DescriptorRegistry& descriptorsRegistry)
{
  const std::string label = "метрика \"" + metric.name + "\"";

  const abm::core::AggregationDescriptor* aggregationDescriptor =
    descriptorsRegistry.getAggregationDescriptor(metric.type);

  if(aggregationDescriptor == nullptr)
  {
    addError(label, "неизвестная агрегация: " + metric.type);
    return std::nullopt;
  }

  const std::optional<abm::core::FieldReference> match = resolveFieldReference(label, metric.param, components);

  if(!match)
    return std::nullopt;

  if(match->read == nullptr)
  {
    addError(label, "поле не читается");
    return std::nullopt;
  }

  return MetricBinding{*match, metric.name, metric.type, *aggregationDescriptor};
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

  for(const auto& [key, value] : config.model.params)
  {
    if(std::optional<Binding> binding = resolveBinding(key, value, model.components, descriptorsRegistry); binding)
      plan.bindings.push_back(std::move(*binding));
  }

  for(const abm::config::Metric& metric : config.metrics)
  {
    if(std::optional<MetricBinding> binding = resolveMetric(metric, model.components, descriptorsRegistry); binding)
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
