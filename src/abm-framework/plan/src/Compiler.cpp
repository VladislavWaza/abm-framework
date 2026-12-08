#include "plan/Compiler.h"

#include <cmath>
#include <limits>
#include <utility>

#include "core/Value.h"
#include "plan/Diagnostics.h"

namespace abm::plan
{

namespace
{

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
std::optional<abm::core::Value> coreValue(const abm::config::Value& source)
{
  switch(source.type())
  {
    case abm::config::Value::Type::Boolean:
      return abm::core::Value{source.asBoolean()};
    case abm::config::Value::Type::Integer:
      return abm::core::Value{source.asInteger()};
    case abm::config::Value::Type::Real:
      return abm::core::Value{source.asReal()};
    default:
      return std::nullopt;
  }
}

} // namespace

Compiler::Compiler(const std::vector<abm::core::ComponentDescriptor>& components,
                   const abm::core::DescriptorRegistry& descriptors, std::vector<abm::common::Message>& messages)
  : m_components{components}
  , m_descriptors{descriptors}
  , m_messages{messages}
{
}

std::optional<Binding> Compiler::compileParam(const std::string_view key, const abm::config::Value& value)
{
  const std::string label = "параметр \"" + std::string{key} + "\"";

  const std::optional<abm::core::FieldReference> field = resolveWritableField(key, label);

  if(!field)
    return std::nullopt;

  const std::optional<ParamSpec> spec = splitParamSpec(value, label);

  if(!spec)
    return std::nullopt;

  const entt::meta_type fieldType = entt::resolve(field->component).data(field->field).type();

  std::shared_ptr<const abm::expr::Expression> initial;
  std::shared_ptr<const abm::expr::Expression> update;

  if(spec->initial)
  {
    const auto compiled = compileValue(*spec->initial, fieldType, label, INITIAL_POLICY);

    if(!compiled)
      return std::nullopt;

    initial = *compiled;
  }

  if(spec->update)
  {
    const auto compiled = compileValue(*spec->update, fieldType, label, UPDATE_POLICY);

    if(!compiled)
      return std::nullopt;

    update = *compiled;
  }

  return Binding{*field, initial, update};
}

std::optional<MetricBinding> Compiler::compileMetric(const abm::config::Metric& metric)
{
  const std::string label = "метрика \"" + metric.name + "\"";

  std::shared_ptr<const abm::expr::Expression> expression = compileText(metric.expression, label);

  if(!expression)
    return std::nullopt;

  if(!satisfies(*expression, METRIC_POLICY, label))
    return std::nullopt;

  if(!expression->usesFields() && !expression->usesStep() && !expression->usesAggregates() &&
     !expression->usesDistributions())
  {
    expression = abm::expr::Expression::literal(expression->evaluate());
  }

  return MetricBinding{metric.name, expression};
}

std::optional<Compiler::ParamSpec> Compiler::splitParamSpec(const abm::config::Value& source,
                                                            const std::string_view label)
{
  if(source.type() != abm::config::Value::Type::Map)
    return ParamSpec{source, std::nullopt};

  const auto& spec = source.asMap();
  const auto initialIt = spec.find("initial");
  const auto updateIt = spec.find("update");

  for(const auto& field : spec)
  {
    if(field.first != "initial" && field.first != "update")
      error(std::string{label} + '.' + field.first, "неизвестный ключ (ожидаются: initial, update)");
  }

  if(initialIt == spec.end() && updateIt == spec.end())
  {
    error(label, "ожидается initial или update");
    return std::nullopt;
  }

  ParamSpec result;

  if(initialIt != spec.end())
    result.initial = initialIt->second;

  if(updateIt != spec.end())
    result.update = updateIt->second;

  return result;
}

std::optional<std::shared_ptr<const abm::expr::Expression>>
Compiler::compileValue(const abm::config::Value& source, const entt::meta_type& fieldType,
                       const std::string_view label, const Policy& policy)
{
  if(source.type() != abm::config::Value::Type::Text)
  {
    const std::optional<abm::core::Value> scalar = coreValue(source);

    if(!scalar)
    {
      error(label, "ожидается скаляр или строка-выражение");
      return std::nullopt;
    }

    abm::core::Value converted;

    if(!convertToField(*scalar, label, fieldType, converted))
      return std::nullopt;

    return abm::expr::Expression::literal(converted);
  }

  std::shared_ptr<const abm::expr::Expression> expression = compileText(source.asText(), label);

  if(!expression)
    return std::nullopt;

  if(!satisfies(*expression, policy, label))
    return std::nullopt;

  if(expression->usesFields() || expression->usesStep() || expression->usesAggregates() ||
     expression->usesDistributions())
  {
    return expression;
  }

  return fold(*expression, fieldType, label);
}

std::shared_ptr<const abm::expr::Expression> Compiler::compileText(const std::string_view text,
                                                                   const std::string_view label)
{
  const abm::expr::ParseResult parsed = abm::expr::ExpressionParser::parse(
    text, [this](const std::string_view name) { return resolveField(name); },
    [this](const std::string_view name, const auto& args) { return resolveCall(name, args); });

  if(!parsed.expression)
  {
    error(label, parsed.error);
    return nullptr;
  }

  return parsed.expression;
}

bool Compiler::satisfies(const abm::expr::Expression& expression, const Policy& policy,
                         const std::string_view label)
{
  if(!policy.fields && expression.usesFields())
  {
    error(label, std::string{policy.subject} + " не может использовать поля агента");
    return false;
  }

  if(!policy.step && expression.usesStep())
  {
    error(label, std::string{policy.subject} + " не может использовать step");
    return false;
  }

  if(!policy.aggregates && expression.usesAggregates())
  {
    error(label, std::string{policy.subject} + " не может использовать агрегаты");
    return false;
  }

  if(!policy.distributions && expression.usesDistributions())
  {
    error(label, std::string{policy.subject} + " не может использовать распределения");
    return false;
  }

  return true;
}

std::optional<std::shared_ptr<const abm::expr::Expression>>
Compiler::fold(const abm::expr::Expression& expression, const entt::meta_type& fieldType,
               const std::string_view label)
{
  abm::core::Value converted;

  if(!convertToField(expression.evaluate(), label, fieldType, converted))
    return std::nullopt;

  return abm::expr::Expression::literal(converted);
}

std::vector<abm::core::FieldReference> Compiler::findFields(const std::string_view name) const
{
  const entt::id_type fieldId = entt::hashed_string::value(name.data(), name.size());
  std::vector<abm::core::FieldReference> matches;

  for(const abm::core::ComponentDescriptor& component : m_components)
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

std::optional<abm::core::FieldReference> Compiler::resolveField(const std::string_view name) const
{
  const std::vector<abm::core::FieldReference> matches = findFields(name);

  if(matches.size() != 1u || matches.front().read == nullptr)
    return std::nullopt;

  return matches.front();
}

std::optional<abm::core::FieldReference> Compiler::resolveWritableField(const std::string_view key,
                                                                       const std::string_view label)
{
  const std::vector<abm::core::FieldReference> matches = findFields(key);

  if(matches.empty())
  {
    error(label, "поле \"" + std::string{key} + "\" не найдено у компонентов модели");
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

    error(label, "поле \"" + std::string{key} + "\" есть у нескольких компонентов: " + names);
    return std::nullopt;
  }

  const abm::core::FieldReference& match = matches.front();
  const entt::meta_data field = entt::resolve(match.component).data(match.field);

  if(field.is_const())
  {
    error(label, "поле неизменяемое");
    return std::nullopt;
  }

  if(match.write == nullptr)
  {
    error(label, "поле не поддерживает запись");
    return std::nullopt;
  }

  return match;
}

abm::expr::CallResolution
Compiler::resolveCall(const std::string_view name,
                      const std::vector<std::shared_ptr<const abm::expr::Expression::Node>>& args) const
{
  using Node = abm::expr::Expression::Node;

  const abm::core::AggregationDescriptor* aggregate = m_descriptors.getAggregationDescriptor(name);
  const abm::core::FunctionDescriptor* function = m_descriptors.getFunctionDescriptor(name);
  const abm::core::DistributionDescriptor* distribution = m_descriptors.getDistributionDescriptor(name);

  const bool singleField = args.size() == 1u && args.front()->type == Node::Type::Field;

  if(aggregate != nullptr && singleField)
  {
    const abm::core::FieldReference& field = args.front()->field;

    if(field.read == nullptr)
      return abm::expr::CallResolution{std::nullopt, "поле агрегации не читается"};

    const entt::meta_data data = entt::resolve(field.component).data(field.field);

    return abm::expr::CallResolution{
      abm::expr::CallPayload{abm::expr::AggregateCall{*aggregate, field, data.type()}}, {}};
  }

  if(function != nullptr && distribution != nullptr)
    return abm::expr::CallResolution{std::nullopt,
                                     "имя \"" + std::string{name} + "\" объявлено и функцией, и распределением"};

  if(function != nullptr && function->arity == args.size())
    return abm::expr::CallResolution{abm::expr::CallPayload{*function}, {}};

  if(distribution != nullptr && distribution->arity == args.size())
    return abm::expr::CallResolution{abm::expr::CallPayload{*distribution}, {}};

  if(aggregate != nullptr)
    return abm::expr::CallResolution{std::nullopt, "агрегация \"" + std::string{name} + "\" ожидает одно поле"};

  if(function != nullptr)
    return abm::expr::CallResolution{
      std::nullopt,
      "функция \"" + std::string{name} + "\" ожидает " + std::to_string(function->arity) + " аргументов"};

  if(distribution != nullptr)
    return abm::expr::CallResolution{
      std::nullopt,
      "распределение \"" + std::string{name} + "\" ожидает " + std::to_string(distribution->arity) + " аргументов"};

  return abm::expr::CallResolution{std::nullopt, "неизвестная функция или распределение: " + std::string{name}};
}

bool Compiler::convertToField(const abm::core::Value& source, const std::string_view label,
                              const entt::meta_type& fieldType, abm::core::Value& out)
{
  const double real = abm::core::toReal(source);

  if(fieldType.info() == entt::type_id<bool>())
  {
    if(real != 0.0 && real != 1.0)
    {
      error(label, "значение несовместимо с логическим полем");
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
        error(label, "значение вне диапазона целого поля");
        return false;
      }

      if(abm::core::hasFraction(source))
        warning(label, "дробная часть отброшена");
    }

    const std::int64_t value = abm::core::toInteger(source);

    if(!fitsIntegral(value, fieldType))
    {
      error(label, "значение вне диапазона целого поля");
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

  error(label, "тип поля не поддерживается конфигом");
  return false;
}

void Compiler::error(const std::string_view label, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Error, joinLabelAndText(label, text)});
}

void Compiler::warning(const std::string_view label, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Warning, joinLabelAndText(label, text)});
}

} // namespace abm::plan
