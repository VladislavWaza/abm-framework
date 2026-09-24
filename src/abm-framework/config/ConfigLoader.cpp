#include "config/ConfigLoader.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace abm::config
{

namespace
{

/// Имена блоков и ключей конфига: единственное место, где они записаны.
constexpr std::string_view MODEL_BLOCK = "model";
constexpr std::string_view AGENTS_BLOCK = "agents";
constexpr std::string_view TIME_BLOCK = "time";
constexpr std::string_view SEED_KEY = "seed";
constexpr std::string_view OUTPUT_BLOCK = "output";
constexpr std::string_view STATISTICS_BLOCK = "statistics";

constexpr std::string_view TYPE_KEY = "type";
constexpr std::string_view PARAMS_KEY = "params";
constexpr std::string_view NAME_KEY = "name";
constexpr std::string_view COUNT_KEY = "count";
constexpr std::string_view STEPS_KEY = "steps";
constexpr std::string_view FORMAT_KEY = "format";
constexpr std::string_view PATH_KEY = "path";

/// Известные ключи каждого узла: всё остальное — ошибка.
constexpr std::string_view TOP_LEVEL_KEYS[]{
  MODEL_BLOCK, AGENTS_BLOCK, TIME_BLOCK, SEED_KEY, OUTPUT_BLOCK, STATISTICS_BLOCK};
constexpr std::string_view SPEC_KEYS[]{TYPE_KEY, PARAMS_KEY};
constexpr std::string_view METRIC_KEYS[]{NAME_KEY, TYPE_KEY, PARAMS_KEY};
constexpr std::string_view AGENT_KEYS[]{COUNT_KEY};
constexpr std::string_view TIME_KEYS[]{STEPS_KEY};
constexpr std::string_view OUTPUT_KEYS[]{FORMAT_KEY, PATH_KEY};

/// Собрать путь по конфигу: `prefix.name`, а в корне — просто `name`.
std::string joinKey(const std::string_view prefix, const std::string_view name)
{
  if(prefix.empty())
    return std::string{name};

  return std::string{prefix} + '.' + std::string{name};
}

/// Перечислить известные ключи для сообщения об ошибке.
std::string knownKeysText(const std::span<const std::string_view> known)
{
  std::string text;

  for(const std::string_view key : known)
  {
    if(!text.empty())
      text += ", ";

    text += key;
  }

  return text;
}

/// Добавить ошибку в диагностику.
void reportError(std::vector<Diagnostic>& diagnostics, std::string key, std::string message)
{
  diagnostics.push_back(Diagnostic{Severity::Error, std::move(key), std::move(message)});
}

/// Взять узел по имени ключа: yaml-cpp принимает ключ строкой.
YAML::Node child(const YAML::Node& node, const std::string_view key)
{
  return node[std::string{key}];
}

/// Сообщить о ключах, которых нет среди известных.
void rejectUnknownKeys(const YAML::Node& node, const std::string_view prefix,
                       const std::span<const std::string_view> known, std::vector<Diagnostic>& diagnostics)
{
  for(const auto& entry : node)
  {
    const std::string name = entry.first.as<std::string>();

    if(std::find(known.begin(), known.end(), std::string_view{name}) != known.end())
      continue;

    reportError(diagnostics, joinKey(prefix, name),
                "неизвестный ключ (известные: " + knownKeysText(known) + ')');
  }
}

/// Проверить, что узел — словарь ключей.
bool requireMap(const YAML::Node& node, const std::string_view key, std::vector<Diagnostic>& diagnostics)
{
  if(node.IsMap())
    return true;

  reportError(diagnostics, std::string{key}, "ожидается словарь ключей");
  return false;
}

/// Разобрать целое число: вся строка должна быть целым без дробной части.
bool parseInteger(const std::string& text, std::int64_t& value)
{
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

/// Разобрать дробное число: вся строка должна быть числом.
bool parseNumber(const std::string& text, double& value)
{
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

/// Превратить узел YAML в значение: скаляр, список или словарь.
/// Скаляр без кавычек разбирается по виду записи, скаляр в кавычках — всегда строка.
Value readValue(const YAML::Node& node)
{
  if(node.IsSequence())
  {
    std::vector<Value> items;
    items.reserve(node.size());

    for(const YAML::Node item : node)
      items.push_back(readValue(item));

    return Value{std::move(items)};
  }

  if(node.IsMap())
  {
    std::map<std::string, Value> items;

    for(const auto& entry : node)
      items[entry.first.as<std::string>()] = readValue(entry.second);

    return Value{std::move(items)};
  }

  if(!node.IsScalar() || node.IsNull())
    return Value{};

  const std::string text = node.as<std::string>();

  if(node.Tag() == "!")
    return Value{text};

  if(text == "true" || text == "false")
    return Value{text == "true"};

  if(std::int64_t integer{}; parseInteger(text, integer))
    return Value{integer};

  if(double number{}; parseNumber(text, number))
    return Value{number};

  return Value{text};
}

/// Прочитать непустую строку из скаляра; иначе сообщить об ошибке.
std::optional<std::string> readText(const YAML::Node& node, const std::string_view key,
                                    std::vector<Diagnostic>& diagnostics)
{
  if(!node.IsScalar() || node.IsNull() || node.as<std::string>().empty())
  {
    reportError(diagnostics, std::string{key}, "ожидается непустая строка");
    return std::nullopt;
  }

  return node.as<std::string>();
}

/// Прочитать целое значение скаляра; иначе сообщить об ошибке.
std::optional<std::int64_t> readInteger(const YAML::Node& node, const std::string_view key,
                                        std::vector<Diagnostic>& diagnostics)
{
  if(!node.IsScalar())
  {
    reportError(diagnostics, std::string{key}, "ожидается целое число");
    return std::nullopt;
  }

  const Value value = readValue(node);

  if(value.kind() != Value::Kind::Integer)
  {
    reportError(diagnostics, std::string{key}, "ожидается целое число");
    return std::nullopt;
  }

  return value.asInteger();
}

/// Разобрать поля узла-механизма: обязательный `type` и необязательный словарь `params`.
std::optional<Spec> readSpecFields(const YAML::Node& node, const std::string_view key,
                                   std::vector<Diagnostic>& diagnostics)
{
  Spec spec;
  bool complete = true;

  const YAML::Node type = child(node, TYPE_KEY);

  if(!type)
  {
    reportError(diagnostics, joinKey(key, TYPE_KEY), "обязательный ключ не задан");
    complete = false;
  }
  else if(auto text = readText(type, joinKey(key, TYPE_KEY), diagnostics))
  {
    spec.type = *std::move(text);
  }
  else
  {
    complete = false;
  }

  if(const YAML::Node params = child(node, PARAMS_KEY))
  {
    if(requireMap(params, joinKey(key, PARAMS_KEY), diagnostics))
    {
      for(const auto& entry : params)
        spec.params[entry.first.as<std::string>()] = readValue(entry.second);
    }
    else
    {
      complete = false;
    }
  }

  if(!complete)
    return std::nullopt;

  return spec;
}

/// Разобрать обязательный блок `model`.
void readModel(const YAML::Node& root, SimulationConfig& config, std::vector<Diagnostic>& diagnostics)
{
  const YAML::Node node = child(root, MODEL_BLOCK);

  if(!node)
  {
    reportError(diagnostics, std::string{MODEL_BLOCK}, "обязательный блок не задан");
    return;
  }

  if(!requireMap(node, MODEL_BLOCK, diagnostics))
    return;

  rejectUnknownKeys(node, MODEL_BLOCK, SPEC_KEYS, diagnostics);

  if(auto spec = readSpecFields(node, MODEL_BLOCK, diagnostics))
    config.model = *std::move(spec);
}

/// Разобрать обязательный блок `agents`.
void readAgents(const YAML::Node& root, SimulationConfig& config, std::vector<Diagnostic>& diagnostics)
{
  const YAML::Node node = child(root, AGENTS_BLOCK);

  if(!node)
  {
    reportError(diagnostics, std::string{AGENTS_BLOCK}, "обязательный блок не задан");
    return;
  }

  if(!requireMap(node, AGENTS_BLOCK, diagnostics))
    return;

  rejectUnknownKeys(node, AGENTS_BLOCK, AGENT_KEYS, diagnostics);

  const std::string key = joinKey(AGENTS_BLOCK, COUNT_KEY);
  const YAML::Node count = child(node, COUNT_KEY);

  if(!count)
  {
    reportError(diagnostics, key, "обязательный ключ не задан");
    return;
  }

  const auto value = readInteger(count, key, diagnostics);

  if(!value)
    return;

  if(*value < 1)
  {
    reportError(diagnostics, key, "нужно целое не меньше 1");
    return;
  }

  config.agents.count = *value;
}

/// Разобрать обязательный блок `time`.
void readTime(const YAML::Node& root, SimulationConfig& config, std::vector<Diagnostic>& diagnostics)
{
  const YAML::Node node = child(root, TIME_BLOCK);

  if(!node)
  {
    reportError(diagnostics, std::string{TIME_BLOCK}, "обязательный блок не задан");
    return;
  }

  if(!requireMap(node, TIME_BLOCK, diagnostics))
    return;

  rejectUnknownKeys(node, TIME_BLOCK, TIME_KEYS, diagnostics);

  const std::string key = joinKey(TIME_BLOCK, STEPS_KEY);
  const YAML::Node steps = child(node, STEPS_KEY);

  if(!steps)
  {
    reportError(diagnostics, key, "обязательный ключ не задан");
    return;
  }

  const auto value = readInteger(steps, key, diagnostics);

  if(!value)
    return;

  if(*value < 1)
  {
    reportError(diagnostics, key, "нужно целое не меньше 1");
    return;
  }

  config.time.steps = *value;
}

/// Разобрать необязательный ключ `seed`.
void readSeed(const YAML::Node& root, SimulationConfig& config, std::vector<Diagnostic>& diagnostics)
{
  const YAML::Node node = child(root, SEED_KEY);

  if(!node)
    return;

  if(const auto value = readInteger(node, SEED_KEY, diagnostics))
    config.seed = *value;
}

/// Разобрать необязательный блок `output`.
void readOutput(const YAML::Node& root, SimulationConfig& config, std::vector<Diagnostic>& diagnostics)
{
  const YAML::Node node = child(root, OUTPUT_BLOCK);

  if(!node)
    return;

  if(!requireMap(node, OUTPUT_BLOCK, diagnostics))
    return;

  rejectUnknownKeys(node, OUTPUT_BLOCK, OUTPUT_KEYS, diagnostics);

  OutputConfig output;

  if(const YAML::Node format = child(node, FORMAT_KEY))
  {
    if(auto text = readText(format, joinKey(OUTPUT_BLOCK, FORMAT_KEY), diagnostics))
      output.format = *std::move(text);
  }

  if(const YAML::Node path = child(node, PATH_KEY))
  {
    if(auto text = readText(path, joinKey(OUTPUT_BLOCK, PATH_KEY), diagnostics))
      output.path = *std::move(text);
  }
  else
  {
    reportError(diagnostics, joinKey(OUTPUT_BLOCK, PATH_KEY), "обязательный ключ не задан");
  }

  config.output = std::move(output);
}

/// Разобрать одну метрику блока `statistics`.
std::optional<MetricSpec> readMetric(const YAML::Node& node, const std::string_view key,
                                     std::vector<Diagnostic>& diagnostics)
{
  if(!requireMap(node, key, diagnostics))
    return std::nullopt;

  rejectUnknownKeys(node, key, METRIC_KEYS, diagnostics);

  MetricSpec metric;
  bool complete = true;

  const YAML::Node name = child(node, NAME_KEY);

  if(!name)
  {
    reportError(diagnostics, joinKey(key, NAME_KEY), "обязательный ключ не задан");
    complete = false;
  }
  else if(auto text = readText(name, joinKey(key, NAME_KEY), diagnostics))
  {
    metric.name = *std::move(text);
  }
  else
  {
    complete = false;
  }

  if(auto aggregate = readSpecFields(node, key, diagnostics))
    metric.aggregate = *std::move(aggregate);
  else
    complete = false;

  if(!complete)
    return std::nullopt;

  return metric;
}

/// Разобрать необязательный блок `statistics`.
void readStatistics(const YAML::Node& root, SimulationConfig& config, std::vector<Diagnostic>& diagnostics)
{
  const YAML::Node node = child(root, STATISTICS_BLOCK);

  if(!node)
    return;

  if(!node.IsSequence())
  {
    reportError(diagnostics, std::string{STATISTICS_BLOCK}, "ожидается список метрик");
    return;
  }

  std::vector<std::string> names;

  for(std::size_t index = 0; index < node.size(); ++index)
  {
    const std::string key = std::string{STATISTICS_BLOCK} + '[' + std::to_string(index) + ']';
    const auto metric = readMetric(node[index], key, diagnostics);

    if(!metric)
      continue;

    if(std::find(names.begin(), names.end(), metric->name) != names.end())
      reportError(diagnostics, joinKey(key, NAME_KEY), "имя метрики уже занято");

    names.push_back(metric->name);
    config.statistics.push_back(*metric);
  }
}

} // namespace

LoadResult ConfigLoader::load(const YAML::Node& root) const
{
  LoadResult result;

  if(!root.IsMap())
  {
    reportError(result.diagnostics, {}, "конфиг должен быть словарём блоков");
    return result;
  }

  rejectUnknownKeys(root, {}, TOP_LEVEL_KEYS, result.diagnostics);

  SimulationConfig config;
  readModel(root, config, result.diagnostics);
  readAgents(root, config, result.diagnostics);
  readTime(root, config, result.diagnostics);
  readSeed(root, config, result.diagnostics);
  readOutput(root, config, result.diagnostics);
  readStatistics(root, config, result.diagnostics);

  if(!result.hasErrors())
    result.config = std::move(config);

  return result;
}

LoadResult ConfigLoader::loadFile(const std::string& path) const
{
  try
  {
    return load(YAML::LoadFile(path));
  }
  catch(const YAML::Exception& error)
  {
    LoadResult result;
    result.diagnostics.push_back(
      Diagnostic{Severity::Error, {}, "не удалось прочитать " + path + ": " + error.what()});

    return result;
  }
}

} // namespace abm::config
