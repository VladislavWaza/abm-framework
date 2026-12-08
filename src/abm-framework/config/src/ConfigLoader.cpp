#include "config/ConfigLoader.h"

#include <charconv>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

namespace abm::config
{

/// Описание узла-значения.
struct ScalarDescriptor
{
  Value::Type type; ///< Вид значения, который ждём.
}; // struct ScalarDescriptor

/// Описание узла-словаря: его ключи.
struct MappingDescriptor
{
  std::vector<FieldDescriptor> fields; ///< Поля вложенного словаря.
}; // struct MappingDescriptor

/// Описание узла-списка: ключи каждого элемента.
struct SequenceDescriptor
{
  std::vector<FieldDescriptor> element; ///< Поля одного элемента списка.
}; // struct SequenceDescriptor

/// Описание узла конфига.
using NodeDescriptor = std::variant<ScalarDescriptor, MappingDescriptor, SequenceDescriptor>;

/// Описание поля конфига.
struct FieldDescriptor
{
  std::string_view name; ///< Ключ в конфиге.
  bool required{false};  ///< Обязателен ли ключ.
  NodeDescriptor node;   ///< Что за ключом: значение, словарь или список.
}; // struct FieldDescriptor

namespace
{

// Имена блоков и ключей конфига.
constexpr std::string_view MODEL_BLOCK = "model";
constexpr std::string_view AGENTS_BLOCK = "agents";
constexpr std::string_view NETWORK_BLOCK = "network";
constexpr std::string_view TIME_BLOCK = "time";
constexpr std::string_view RANDOM_BLOCK = "random";
constexpr std::string_view OUTPUT_BLOCK = "output";
constexpr std::string_view METRICS_BLOCK = "metrics";

constexpr std::string_view TYPE_KEY = "type";
constexpr std::string_view PARAMS_KEY = "params";
constexpr std::string_view NAME_KEY = "name";
constexpr std::string_view COUNT_KEY = "count";
constexpr std::string_view GROUPS_KEY = "groups";
constexpr std::string_view STEPS_KEY = "steps";
constexpr std::string_view FORMAT_KEY = "format";
constexpr std::string_view PATH_KEY = "path";
constexpr std::string_view PARAM_KEY = "param";

/// Взять дочерний узел по имени ключа.
YAML::Node child(const YAML::Node& yaml, const std::string_view key)
{
  return yaml[std::string{key}];
}

/// Есть ли в описании поле с таким ключом.
bool hasField(const std::vector<FieldDescriptor>& fields, const std::string_view name)
{
  for(const FieldDescriptor& field : fields)
  {
    if(field.name == name)
      return true;
  }

  return false;
}

/// Перечислить ключи описания через запятую.
std::string joinNames(const std::vector<FieldDescriptor>& fields)
{
  std::string text;

  for(const FieldDescriptor& field : fields)
  {
    if(!text.empty())
      text += ", ";

    text += field.name;
  }

  return text;
}

/// Назвать вид значения для сообщения.
std::string_view typeName(const Value::Type type)
{
  switch(type)
  {
    case Value::Type::Null:
      return "значение";
    case Value::Type::Boolean:
      return "true или false";
    case Value::Type::Integer:
      return "целое число";
    case Value::Type::Real:
      return "вещественное число";
    case Value::Type::Text:
      return "непустая строка";
    case Value::Type::List:
      return "список";
    case Value::Type::Map:
      return "словарь значений";
  }

  return "значение";
}

/// Разобрать число.
template<typename Number>
bool parseNumber(const std::string& text, Number& value)
{
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

/// Превратить узел в значение.
Value readValue(const YAML::Node& yaml)
{
  if(yaml.IsSequence())
  {
    std::vector<Value> items;

    for(const YAML::Node item : yaml)
      items.push_back(readValue(item));

    return Value{std::move(items)};
  }

  if(yaml.IsMap())
  {
    std::map<std::string, Value> items;

    for(const auto& entry : yaml)
      items[entry.first.as<std::string>()] = readValue(entry.second);

    return Value{std::move(items)};
  }

  if(!yaml.IsScalar() || yaml.IsNull())
    return Value{};

  const std::string text = yaml.as<std::string>();

  if(yaml.Tag() == "!")
    return Value{text};

  if(text == "true" || text == "false")
    return Value{text == "true"};

  if(std::int64_t integer{}; parseNumber(text, integer))
    return Value{integer};

  if(double real{}; parseNumber(text, real))
    return Value{real};

  return Value{text};
}

/// Описать структуру конфига: блоки, их ключи и виды значений.
std::vector<FieldDescriptor> getConfigDescriptor()
{
  const std::vector<FieldDescriptor> NODE_FIELDS{
    FieldDescriptor{.name = TYPE_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
    FieldDescriptor{.name = PARAMS_KEY, .node = ScalarDescriptor{Value::Type::Map}},
  };

  const std::vector<FieldDescriptor> GROUP_FIELDS{
    FieldDescriptor{.name = NAME_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
    FieldDescriptor{.name = COUNT_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Integer}},
    FieldDescriptor{.name = PARAMS_KEY, .node = ScalarDescriptor{Value::Type::Map}},
  };

  const std::vector<FieldDescriptor> AGENT_FIELDS{
    FieldDescriptor{.name = COUNT_KEY, .node = ScalarDescriptor{Value::Type::Integer}},
    FieldDescriptor{.name = GROUPS_KEY, .node = SequenceDescriptor{.element = GROUP_FIELDS}},
  };

  const std::vector<FieldDescriptor> TIME_FIELDS{
    FieldDescriptor{.name = STEPS_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Integer}},
  };

  const std::vector<FieldDescriptor> OUTPUT_FIELDS{
    FieldDescriptor{.name = FORMAT_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
    FieldDescriptor{.name = PATH_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
  };

  std::vector<FieldDescriptor> METRIC_FIELDS{
    FieldDescriptor{.name = NAME_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
    FieldDescriptor{.name = TYPE_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
    FieldDescriptor{.name = PARAM_KEY, .required = true, .node = ScalarDescriptor{Value::Type::Text}},
  };

  return {
    FieldDescriptor{.name = MODEL_BLOCK, .required = true, .node = MappingDescriptor{.fields = NODE_FIELDS}},
    FieldDescriptor{.name = AGENTS_BLOCK, .required = true, .node = MappingDescriptor{.fields = AGENT_FIELDS}},
    FieldDescriptor{.name = NETWORK_BLOCK, .node = MappingDescriptor{.fields = NODE_FIELDS}},
    FieldDescriptor{.name = TIME_BLOCK, .required = true, .node = MappingDescriptor{.fields = TIME_FIELDS}},
    FieldDescriptor{.name = RANDOM_BLOCK, .node = ScalarDescriptor{Value::Type::Map}},
    FieldDescriptor{.name = OUTPUT_BLOCK, .required = true, .node = MappingDescriptor{.fields = OUTPUT_FIELDS}},
    FieldDescriptor{.name = METRICS_BLOCK, .node = SequenceDescriptor{.element = METRIC_FIELDS}},
  };
}

} // namespace

void ConfigLoader::addMessage(const std::string_view path, const std::string_view text)
{
  const std::string prefix = path.empty() ? std::string{} : std::string{path} + ": ";
  m_messages.push_back(abm::common::Message{abm::common::LogLevel::Error, prefix + std::string{text}});
}

std::string ConfigLoader::joinPath(const std::string_view prefix, const std::string_view name)
{
  if(prefix.empty())
    return std::string{name};

  return std::string{prefix} + '.' + std::string{name};
}

std::string ConfigLoader::joinIndex(const std::string_view parent, const std::size_t index)
{
  return std::string{parent} + '[' + std::to_string(index) + ']';
}

void ConfigLoader::reportUnknownKeys(const YAML::Node& yaml, const std::string_view path,
                                     const std::vector<FieldDescriptor>& fields)
{
  for(const auto& entry : yaml)
  {
    const std::string name = entry.first.as<std::string>();

    if(hasField(fields, name))
      continue;

    addMessage(joinPath(path, name), "неизвестный ключ (ожидаются: " + joinNames(fields) + ')');
  }
}

bool ConfigLoader::readNode(const ScalarDescriptor& descriptor, const YAML::Node& yaml, const std::string_view path,
                            Value& out)
{
  out = readValue(yaml);

  if(out.type() != descriptor.type || (descriptor.type == Value::Type::Text && out.asText().empty()))
  {
    addMessage(path, "ожидается " + std::string{typeName(descriptor.type)});
    return false;
  }

  return true;
}

bool ConfigLoader::readNode(const MappingDescriptor& descriptor, const YAML::Node& yaml, const std::string_view path,
                            Value& out)
{
  std::map<std::string, Value> node;

  if(!readFields(yaml, path, descriptor.fields, node))
    return false;

  out = Value{std::move(node)};
  return true;
}

bool ConfigLoader::readNode(const SequenceDescriptor& descriptor, const YAML::Node& yaml, const std::string_view path,
                            Value& out)
{
  if(!yaml.IsSequence())
  {
    addMessage(path, "ожидается список");
    return false;
  }

  std::vector<Value> items;
  bool ok = true;

  for(std::size_t index = 0; index < yaml.size(); ++index)
  {
    std::map<std::string, Value> element;

    if(readFields(yaml[index], joinIndex(path, index), descriptor.element, element))
      items.push_back(Value{std::move(element)});
    else
      ok = false;
  }

  out = Value{std::move(items)};
  return ok;
}

bool ConfigLoader::readField(const YAML::Node& yaml, const std::string_view path, const FieldDescriptor& field,
                             Value& out)
{
  return std::visit([&](const auto& descriptor) { return readNode(descriptor, yaml, path, out); }, field.node);
}

bool ConfigLoader::readFields(const YAML::Node& yaml, const std::string_view path,
                              const std::vector<FieldDescriptor>& fields, std::map<std::string, Value>& node)
{
  if(!yaml.IsMap())
  {
    addMessage(path, "ожидается словарь ключей");
    return false;
  }

  reportUnknownKeys(yaml, path, fields);

  bool ok = true;

  for(const FieldDescriptor& field : fields)
  {
    const std::string fieldPath = joinPath(path, field.name);
    const YAML::Node value = child(yaml, field.name);

    if(!value)
    {
      if(field.required)
      {
        addMessage(fieldPath, std::holds_alternative<ScalarDescriptor>(field.node) ? "обязательный ключ не задан"
                                                                                  : "обязательный блок не задан");
        ok = false;
      }

      continue;
    }

    Value item;

    if(readField(value, fieldPath, field, item))
      node[std::string{field.name}] = std::move(item);
    else
      ok = false;
  }

  return ok;
}

const Value& ConfigLoader::getRequiredValue(const std::map<std::string, Value>& node, const std::string_view key)
{
  return node.at(std::string{key});
}

Value ConfigLoader::getOptionalValue(const std::map<std::string, Value>& node, const std::string_view key)
{
  const auto value = node.find(std::string{key});

  return value == node.end() ? Value{} : value->second;
}

Node ConfigLoader::makeNode(const std::map<std::string, Value>& node)
{
  Node result;
  result.type = getRequiredValue(node, TYPE_KEY).asText();

  if(const Value& params = getOptionalValue(node, PARAMS_KEY); params.type() != Value::Type::Null)
    result.params = params.asMap();

  return result;
}

std::vector<AgentGroupConfig> ConfigLoader::makeAgentGroups(const std::vector<Value>& items)
{
  std::vector<AgentGroupConfig> groups;
  groups.reserve(items.size());

  for(const Value& item : items)
  {
    const auto& node = item.asMap();

    AgentGroupConfig group;
    group.name = getRequiredValue(node, NAME_KEY).asText();
    group.count = getRequiredValue(node, COUNT_KEY).asInteger();

    if(const Value& params = getOptionalValue(node, PARAMS_KEY); params.type() != Value::Type::Null)
      group.params = params.asMap();

    groups.push_back(std::move(group));
  }

  return groups;
}

std::vector<Metric> ConfigLoader::getMetrics(const std::vector<Value>& items)
{
  std::vector<Metric> metrics;

  for(std::size_t index = 0; index < items.size(); ++index)
  {
    const auto& node = items[index].asMap();

    Metric metric;
    metric.name = getRequiredValue(node, NAME_KEY).asText();
    metric.type = getRequiredValue(node, TYPE_KEY).asText();
    metric.param = getRequiredValue(node, PARAM_KEY).asText();

    for(const Metric& other : metrics)
    {
      if(other.name == metric.name)
      {
        addMessage(joinPath(joinIndex(METRICS_BLOCK, index), NAME_KEY), "имя метрики уже занято");
        break;
      }
    }

    metrics.push_back(std::move(metric));
  }

  return metrics;
}

SimulationConfig ConfigLoader::bindConfig(const std::map<std::string, Value>& root)
{
  SimulationConfig config;

  config.model = makeNode(getRequiredValue(root, MODEL_BLOCK).asMap());

  const auto& agents = getRequiredValue(root, AGENTS_BLOCK).asMap();
  const Value count = getOptionalValue(agents, COUNT_KEY);
  const Value groups = getOptionalValue(agents, GROUPS_KEY);

  if(count.type() != Value::Type::Null)
    config.agents.count = count.asInteger();

  if(groups.type() != Value::Type::Null)
    config.agents.groups = makeAgentGroups(groups.asList());

  if(const Value& network = getOptionalValue(root, NETWORK_BLOCK); network.type() != Value::Type::Null)
    config.network = makeNode(network.asMap());

  config.time.steps = getRequiredValue(getRequiredValue(root, TIME_BLOCK).asMap(), STEPS_KEY).asInteger();

  if(const Value& random = getOptionalValue(root, RANDOM_BLOCK); random.type() != Value::Type::Null)
    config.random = random.asMap();

  const auto& output = getRequiredValue(root, OUTPUT_BLOCK).asMap();
  config.output.format = getRequiredValue(output, FORMAT_KEY).asText();
  config.output.path = getRequiredValue(output, PATH_KEY).asText();

  if(const Value& metrics = getOptionalValue(root, METRICS_BLOCK); metrics.type() != Value::Type::Null)
    config.metrics = getMetrics(metrics.asList());

  return config;
}

LoadResult ConfigLoader::load(const YAML::Node& root)
{
  m_messages.clear();

  LoadResult result;

  if(!root.IsMap())
  {
    addMessage({}, "конфиг должен быть словарём блоков");
  }
  else
  {
    std::map<std::string, Value> node;

    if(readFields(root, {}, getConfigDescriptor(), node))
      result.config = bindConfig(node);
  }

  result.messages = std::move(m_messages);

  if(result.hasErrors())
    result.config.reset();

  return result;
}

LoadResult ConfigLoader::loadFile(const std::string& path)
{
  m_messages.clear();

  try
  {
    return load(YAML::LoadFile(path));
  }
  catch(const YAML::Exception& error)
  {
    addMessage({}, "не удалось прочитать " + path + ": " + error.what());

    LoadResult result;
    result.messages = std::move(m_messages);

    return result;
  }
}

} // namespace abm::config
