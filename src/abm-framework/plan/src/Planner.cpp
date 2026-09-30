#include "plan/Planner.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include "core/Reflection.h"

namespace abm::plan
{

namespace
{

/// Диапазон значений std::int64_t, представимый в double.
constexpr double INT64_MIN_DOUBLE = -9223372036854775808.0;
constexpr double INT64_MAX_DOUBLE = 9223372036854775808.0;

/// Собрать сообщение из пути по конфигу и текста.
std::string withPath(const std::string_view path, const std::string_view text)
{
  return path.empty() ? std::string{text} : std::string{path} + ": " + std::string{text};
}

/// Поле компонента, найденное по имени.
struct FieldMatch
{
  entt::id_type component; ///< Тип компонента, у которого нашлось поле.
  entt::meta_data field;   ///< Мета-поле компонента.
}; // struct FieldMatch

/// Найти поле по имени среди компонентов модели.
/// @param components Компоненты модели.
/// @param fieldId Хеш имени поля.
/// @return Все поля с таким именем (0, 1 или несколько).
std::vector<FieldMatch> findFields(const std::vector<abm::core::ComponentDescriptor>& components,
                                   const entt::id_type fieldId)
{
  std::vector<FieldMatch> matches;

  for(const abm::core::ComponentDescriptor& component : components)
  {
    component.reflect();

    const entt::meta_type type = entt::resolve(component.id);
    const entt::meta_data field = type.data(fieldId);

    if(field)
      matches.push_back(FieldMatch{.component = component.id, .field = field});
  }

  return matches;
}

/// Перечислить C++-имена компонентов-кандидатов через запятую.
std::string candidates(const std::vector<FieldMatch>& matches)
{
  std::string text;

  for(const FieldMatch& match : matches)
  {
    if(!text.empty())
      text += ", ";

    text.append(entt::resolve(match.component).info().name());
  }

  return text;
}

/// Привести значение конфига к типу поля.
/// @param source Значение из конфига.
/// @param fieldType Тип поля компонента.
/// @param out[out] Значение точного типа поля.
/// @param text[out] Сообщение: что не подошло или что потеряно.
/// @param warning[out] true, если значение записано, но с потерей данных.
/// @return true, если значение совместимо с полем.
bool convertToField(const abm::config::Value& source, const entt::meta_type& fieldType, entt::meta_any& out,
                    std::string& text, bool& warning)
{
  warning = false;

  const bool isBoolean = fieldType.info() == entt::type_id<bool>();
  const bool isInteger = fieldType.info() == entt::type_id<std::int64_t>();
  const bool isReal = fieldType.info() == entt::type_id<double>();

  if(!isBoolean && !isInteger && !isReal)
  {
    text = "тип поля не поддерживается конфигом";
    return false;
  }

  if(source.type() == abm::config::Value::Type::Text)
  {
    text = "строки-выражения: слой выражений ещё не реализован";
    return false;
  }

  if(isBoolean)
  {
    if(source.type() == abm::config::Value::Type::Boolean)
    {
      out = entt::meta_any{source.asBoolean()};
      return true;
    }

    if(source.type() == abm::config::Value::Type::Integer && (source.asInteger() == 0 || source.asInteger() == 1))
    {
      out = entt::meta_any{source.asInteger() == 1};
      return true;
    }

    if(source.type() == abm::config::Value::Type::Real && (source.asReal() == 0.0 || source.asReal() == 1.0))
    {
      out = entt::meta_any{source.asReal() == 1.0};
      return true;
    }

    text = "в логическое поле можно записать только true, false, 0 или 1";
    return false;
  }

  if(isInteger)
  {
    if(source.type() == abm::config::Value::Type::Integer)
    {
      out = entt::meta_any{source.asInteger()};
      return true;
    }

    if(source.type() == abm::config::Value::Type::Real)
    {
      const double value = source.asReal();

      if(!std::isfinite(value) || value < INT64_MIN_DOUBLE || value >= INT64_MAX_DOUBLE)
      {
        text = "значение вне диапазона целого поля";
        return false;
      }

      warning = value != std::trunc(value);
      out = entt::meta_any{static_cast<std::int64_t>(value)};

      if(warning)
        text = "дробная часть отброшена";

      return true;
    }

    text = "в целое поле можно записать только целое число";
    return false;
  }

  if(source.type() == abm::config::Value::Type::Integer)
  {
    out = entt::meta_any{static_cast<double>(source.asInteger())};
    return true;
  }

  if(source.type() == abm::config::Value::Type::Real)
  {
    out = entt::meta_any{source.asReal()};
    return true;
  }

  text = "в числовое поле можно записать только число";
  return false;
}

} // namespace

void Planner::addError(const std::string_view path, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Error, withPath(path, text)});
}

void Planner::addWarning(const std::string_view path, const std::string_view text)
{
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Warning, withPath(path, text)});
}

std::optional<Binding> Planner::resolveBinding(const std::string_view key, const abm::config::Value& value,
                                               const std::vector<abm::core::ComponentDescriptor>& components)
{
  const entt::id_type fieldId = entt::hashed_string::value(key.data(), key.size());
  const std::string path = "model.params." + std::string{key};
  const std::vector<FieldMatch> matches = findFields(components, fieldId);

  if(matches.empty())
  {
    addError(path, "нет поля с таким именем у компонентов модели");
    return std::nullopt;
  }

  if(matches.size() > 1u)
  {
    addError(path, "поле есть у нескольких компонентов: " + candidates(matches));
    return std::nullopt;
  }

  const FieldMatch& match = matches.front();

  if(match.field.is_const())
  {
    addError(path, "поле неизменяемое");
    return std::nullopt;
  }

  if(!abm::core::canWrite(match.field))
  {
    addError(path, "поле не параметризуется");
    return std::nullopt;
  }

  entt::meta_any converted;
  std::string problem;
  bool warning = false;

  if(!convertToField(value, match.field.type(), converted, problem, warning))
  {
    addError(path, problem);
    return std::nullopt;
  }

  if(warning)
    addWarning(path, problem);

  return Binding{.component = match.component, .field = fieldId, .value = std::move(converted)};
}

std::optional<MetricBinding> Planner::resolveMetric(const abm::config::Metric& metric, const std::size_t index,
                                                    const std::vector<abm::core::ComponentDescriptor>& components,
                                                    const AggregationRegistry& aggregations)
{
  const std::string path = "metrics[" + std::to_string(index) + ']';

  if(!aggregations.contains(metric.aggregation.type))
  {
    addError(path + ".type", "неизвестная агрегация: " + metric.aggregation.type);
    return std::nullopt;
  }

  const auto field = metric.aggregation.params.find("field");

  if(field == metric.aggregation.params.end() || field->second.type() != abm::config::Value::Type::Text ||
     field->second.asText().empty())
  {
    addError(path + ".params.field", "укажите имя поля компонента");
    return std::nullopt;
  }

  const std::string& fieldName = field->second.asText();
  const entt::id_type fieldId = entt::hashed_string::value(fieldName.data(), fieldName.size());
  const std::vector<FieldMatch> matches = findFields(components, fieldId);

  if(matches.empty())
  {
    addError(path + ".params.field", "нет поля с таким именем у компонентов модели");
    return std::nullopt;
  }

  if(matches.size() > 1u)
  {
    addError(path + ".params.field", "поле есть у нескольких компонентов: " + candidates(matches));
    return std::nullopt;
  }

  if(!abm::core::canRead(matches.front().field))
  {
    addError(path + ".params.field", "поле не читается");
    return std::nullopt;
  }

  return MetricBinding{.column = metric.name,
                       .aggregation = metric.aggregation.type,
                       .component = matches.front().component,
                       .field = fieldId};
}

PlanResult Planner::build(const abm::config::SimulationConfig& config, const DescriptorRegistry& descriptors,
                          const AggregationRegistry& aggregations)
{
  m_messages.clear();

  PlanResult result;

  BuildPlan plan;
  plan.agentCount = config.agents.count;
  plan.steps = config.time.steps;

  if(plan.agentCount < 1)
    addError("agents.count", "должно быть не меньше 1");

  if(plan.steps < 1)
    addError("time.steps", "должно быть не меньше 1");

  const ModelDescriptor* model = descriptors.get(config.model.type);

  if(model == nullptr)
  {
    addError("model.type", "неизвестная модель: " + config.model.type);
  }
  else
  {
    plan.components = model->components;
    plan.systems = model->systems;
    std::stable_sort(plan.systems.begin(), plan.systems.end(),
                     [](const SystemDescriptor& left, const SystemDescriptor& right)
                     {
                       if(left.phase != right.phase)
                         return left.phase < right.phase;

                       return left.priority < right.priority;
                     });
    plan.buffered = model->buffered_components;

    for(const auto& [key, value] : config.model.params)
    {
      if(std::optional<Binding> binding = resolveBinding(key, value, model->components); binding)
        plan.bindings.push_back(std::move(*binding));
    }

    for(std::size_t index = 0; index < config.metrics.size(); ++index)
    {
      if(std::optional<MetricBinding> metric = resolveMetric(config.metrics[index], index, model->components, aggregations);
         metric)
      {
        plan.metrics.push_back(std::move(*metric));
      }
    }
  }

  result.messages = std::move(m_messages);

  if(!result.hasErrors())
    result.plan = std::move(plan);

  return result;
}

} // namespace abm::plan
