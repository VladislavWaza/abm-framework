#include <gtest/gtest.h>

#include <yaml-cpp/yaml.h>

#include <cstdint>
#include <string>

#include "config/ConfigLoader.h"

namespace
{

/// Разобрать конфиг из текста YAML.
abm::config::LoadResult loadText(const std::string& text)
{
  abm::config::ConfigLoader loader;
  return loader.load(YAML::Load(text));
}

/// Прочитать фикстуру из каталога данных.
abm::config::LoadResult loadFixture(const std::string& name)
{
  abm::config::ConfigLoader loader;
  return loader.loadFile(std::string{ABM_TEST_DATA_DIR} + '/' + name);
}

/// Есть ли ошибка с таким путём по конфигу.
bool hasMessage(const abm::config::LoadResult& result, const std::string& path)
{
  const std::string prefix = path + ": ";

  for(const abm::common::Message& message : result.messages)
  {
    if(message.level == abm::common::LogLevel::Error && message.text.starts_with(prefix))
      return true;
  }

  return false;
}

} // namespace

// обязательные блоки читаются, остальное — по умолчанию.
TEST(Config, LoadsMinimalConfig)
{
  const abm::config::LoadResult result = loadText(R"(
model:
  type: bass
  params:
    p: 0.03
    q: 0.38

agents:
  count: 1000

time:
  steps: 100

output:
  format: csv
  path: out/bass.csv
)");

  ASSERT_TRUE(result.config.has_value());
  const abm::config::SimulationConfig& config = *result.config;

  EXPECT_EQ("bass", config.model.type);
  ASSERT_EQ(1u, config.model.params.count("p"));
  EXPECT_EQ(abm::config::Value::Type::Real, config.model.params.at("p").type());
  EXPECT_DOUBLE_EQ(0.03, config.model.params.at("p").asReal());
  EXPECT_DOUBLE_EQ(0.38, config.model.params.at("q").asReal());
  EXPECT_EQ(std::int64_t{1000}, config.agents.count);
  EXPECT_EQ(std::int64_t{100}, config.time.steps);
  EXPECT_TRUE(config.random.empty());
  EXPECT_EQ("csv", config.output.format);
  EXPECT_EQ("out/bass.csv", config.output.path);
  EXPECT_TRUE(config.metrics.empty());
  EXPECT_FALSE(result.hasErrors());
}

// группы агентов и сеть читаются как сырое дерево значений.
TEST(Config, LoadsGroupsAndNetworkStructure)
{
  const abm::config::LoadResult result = loadText(R"YAML(
model:
  type: bass
  params:
    p: 0.03
    q: {initial: 0.38}
agents:
  groups:
    - name: innovators
      count: 100
      params:
        p: {initial: "normal(0.03, 0.01)"}
    - name: imitators
      count: 900
      params:
        q: {update: "0.38 + 0.01*step"}
network:
  type: er
  params: {mean_degree: 6}
time: {steps: 10}
output: {format: csv, path: out/bass.csv}
)YAML");

  ASSERT_TRUE(result.config.has_value());
  const abm::config::SimulationConfig& config = *result.config;

  ASSERT_EQ(2u, config.agents.groups.size());
  EXPECT_EQ(std::int64_t{0}, config.agents.count);
  EXPECT_EQ("innovators", config.agents.groups[0].name);
  EXPECT_EQ(std::int64_t{100}, config.agents.groups[0].count);
  EXPECT_EQ(abm::config::Value::Type::Map, config.model.params.at("q").type());
  EXPECT_EQ(abm::config::Value::Type::Map, config.agents.groups[0].params.at("p").type());
  EXPECT_EQ("0.38 + 0.01*step", config.agents.groups[1].params.at("q").asMap().at("update").asText());
  ASSERT_TRUE(config.network.has_value());
  EXPECT_EQ("er", config.network->type);
  EXPECT_EQ(abm::config::Value::Type::Integer, config.network->params.at("mean_degree").type());
}

// загрузчик принимает семантически неверные значения: их проверяет Planner.
TEST(Config, AcceptsSemanticallyInvalidValues)
{
  const abm::config::LoadResult result = loadText(R"(
model:
  type: bass
  params:
    p: {initial: 0.03, wrong: fast}
agents:
  count: 10
  groups:
    - {name: g, count: 10, params: {p: {initial: 1, extra: 2}}}
network: {type: er, params: {x: 1}}
time: {steps: 1}
output: {format: json, path: out/result.json}
)");

  ASSERT_TRUE(result.config.has_value());
  EXPECT_FALSE(result.hasErrors());
}

// узел требует непустой type: пустой и отсутствующий недопустимы одинаково.
TEST(Config, RequiresNonEmptyNodeType)
{
  const abm::config::LoadResult empty = loadText(R"(
model: {type: ""}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(empty, "model.type"));

  const abm::config::LoadResult missing = loadText(R"(
model: {params: {p: 0.03}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(missing.config.has_value());
  EXPECT_TRUE(hasMessage(missing, "model.type"));
}

// обязательные ключи блоков: group.count, metric.name, metric.expr.
TEST(Config, RequiresMandatoryKeys)
{
  const abm::config::LoadResult group = loadText(R"(
model: {type: bass}
agents:
  groups:
    - {name: g}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(group, "agents.groups[0].count"));

  const abm::config::LoadResult metricName = loadText(R"YAML(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {expr: "count(adopted)"}
)YAML");

  EXPECT_TRUE(hasMessage(metricName, "metrics[0].name"));

  const abm::config::LoadResult metricExpression = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted}
)");

  EXPECT_TRUE(hasMessage(metricExpression, "metrics[0].expr"));
}

// groups должен быть списком.
TEST(Config, RejectsGroupsThatIsNotAList)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents:
  groups: {}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "agents.groups"));
}

// network требует type.
TEST(Config, RejectsNetworkWithoutType)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
network: {params: {mean_degree: 6}}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "network.type"));
}

// params сети должен быть словарём.
TEST(Config, RejectsNetworkParamsThatIsNotMap)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
network: {type: er, params: []}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "network.params"));
}

// значение из конфига сохраняется деревом: числа, строка, список и словарь.
TEST(Config, KeepsValueTree)
{
  const abm::config::LoadResult result = loadText(R"(
model:
  type: bass
  params:
    p: 3
    q: 0.38
    flag: true
    label: "0.7"
    weights: [0.7, 0.3]
    nested: {field: adopted}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_TRUE(result.config.has_value());
  const auto& params = result.config->model.params;

  EXPECT_EQ(abm::config::Value::Type::Integer, params.at("p").type());
  EXPECT_EQ(std::int64_t{3}, params.at("p").asInteger());
  EXPECT_EQ(abm::config::Value::Type::Real, params.at("q").type());
  EXPECT_EQ(abm::config::Value::Type::Boolean, params.at("flag").type());
  EXPECT_TRUE(params.at("flag").asBoolean());
  EXPECT_EQ(abm::config::Value::Type::Text, params.at("label").type());
  EXPECT_EQ("0.7", params.at("label").asText());
  EXPECT_EQ(abm::config::Value::Type::List, params.at("weights").type());
  EXPECT_EQ(2u, params.at("weights").asList().size());
  EXPECT_EQ(abm::config::Value::Type::Map, params.at("nested").type());
  EXPECT_EQ(abm::config::Value::Type::Text, params.at("nested").asMap().at("field").type());
}

// блок random читается как словарь: имена потоков и значения проверяет план.
TEST(Config, LoadsRandomBlock)
{
  const abm::config::LoadResult loaded = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
random: {master_seed: 42, topology: 1001, bogus: "x"}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_TRUE(loaded.config.has_value());
  ASSERT_EQ(3u, loaded.config->random.size());
  EXPECT_EQ(std::int64_t{42}, loaded.config->random.at("master_seed").asInteger());
  EXPECT_EQ(std::int64_t{1001}, loaded.config->random.at("topology").asInteger());
  EXPECT_EQ("x", loaded.config->random.at("bogus").asText());

  const abm::config::LoadResult broken = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
random: [42]
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(broken, "random"));
}

// неизвестный ключ — ошибка с путём по конфигу: блок, группа, узел.
TEST(Config, RejectsUnknownKeys)
{
  const abm::config::LoadResult block = loadText(R"(
memory: {type: small_world}
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(block.config.has_value());
  EXPECT_TRUE(hasMessage(block, "memory"));

  const abm::config::LoadResult group = loadText(R"(
model: {type: bass}
agents:
  groups:
    - {name: g, count: 1, weight: 2}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(group, "agents.groups[0].weight"));

  const abm::config::LoadResult node = loadText(R"(
model: {type: bass, weight: 0.7}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(node, "model.weight"));
}

// каждый обязательный блок сообщается отдельно.
TEST(Config, RequiresMandatoryBlocks)
{
  const abm::config::LoadResult result = loadText("random: {master_seed: 7}\n");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "model"));
  EXPECT_TRUE(hasMessage(result, "agents"));
  EXPECT_TRUE(hasMessage(result, "time"));
}

// значения нецелых типов не принимаются там, где ожидается целое.
TEST(Config, RejectsNonIntegerValues)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: "много"}
time: {steps: 1.5}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "agents.count"));
  EXPECT_TRUE(hasMessage(result, "time.steps"));
}

// блок output требует и format, и path.
TEST(Config, RequiresOutputFormatAndPath)
{
  const abm::config::LoadResult withoutPath = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv}
)");

  EXPECT_TRUE(hasMessage(withoutPath, "output.path"));

  const abm::config::LoadResult withoutFormat = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(withoutFormat, "output.format"));
}

// имена метрик должны различаться: иначе колонки не различить.
TEST(Config, RejectsDuplicateMetricNames)
{
  const abm::config::LoadResult result = loadText(R"YAML(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted, expr: "count(adopted)"}
  - {name: adopted, expr: "mean(adopted)"}
)YAML");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "metrics[1].name"));
}

// неизвестный ключ метрики — структурная ошибка.
TEST(Config, RejectsUnknownMetricKey)
{
  const abm::config::LoadResult result = loadText(R"YAML(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted, expr: "count(adopted)", extra: 1}
)YAML");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "metrics[0].extra"));
}

// метрики задаются списком, а не словарём.
TEST(Config, RejectsMetricsThatIsNotAList)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics: {name: adopted}
)");

  EXPECT_TRUE(hasMessage(result, "metrics"));
}

// сообщаются все ошибки сразу, а не первая.
TEST(Config, CollectsAllErrors)
{
  const abm::config::LoadResult result = loadText(R"(
agents: {count: 1, foo: 1}
time: {steps: "abc"}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "model"));
  EXPECT_TRUE(hasMessage(result, "agents.foo"));
  EXPECT_TRUE(hasMessage(result, "time.steps"));
  EXPECT_EQ(3u, result.messages.size());
}

// корень конфига — словарь блоков, а не что-то другое.
TEST(Config, RejectsNonMapRoot)
{
  EXPECT_FALSE(loadText("- a\n- b\n").config.has_value());
  EXPECT_FALSE(loadText("42\n").config.has_value());
}

// синтаксически битый YAML сообщается ошибкой, а не исключением.
TEST(Config, ReportsBrokenYamlAsError)
{
  const abm::config::LoadResult result = loadFixture("broken.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_FALSE(result.messages.empty());
  EXPECT_EQ(abm::common::LogLevel::Error, result.messages.front().level);
}

// отсутствующий файл сообщается ошибкой, а не исключением.
TEST(Config, ReportsMissingFileAsError)
{
  const abm::config::LoadResult result = loadFixture("nosuch.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_FALSE(result.messages.empty());
  EXPECT_EQ(abm::common::LogLevel::Error, result.messages.front().level);
}

// документ без блоков (файл из одних комментариев) — ошибка о словаре блоков.
TEST(Config, RejectsDocumentWithoutBlocks)
{
  const abm::config::LoadResult result = loadFixture("noBlocks.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_EQ(1u, result.messages.size());
  EXPECT_EQ(abm::common::LogLevel::Error, result.messages.front().level);
  EXPECT_EQ("конфиг должен быть словарём блоков", result.messages.front().text);
}

// конфиг из файла читается целиком: блоки, вывод и метрики.
TEST(Config, LoadsFullFixture)
{
  const abm::config::LoadResult result = loadFixture("full.yaml");

  ASSERT_TRUE(result.config.has_value());
  EXPECT_EQ("bass", result.config->model.type);
  EXPECT_EQ(std::int64_t{10000}, result.config->agents.count);
  EXPECT_EQ(std::int64_t{200}, result.config->time.steps);
  ASSERT_TRUE(result.config->random.contains("master_seed"));
  EXPECT_EQ(std::int64_t{42}, result.config->random.at("master_seed").asInteger());
  EXPECT_EQ("out/bass.csv", result.config->output.path);
  ASSERT_EQ(2u, result.config->metrics.size());
  EXPECT_EQ("adopted", result.config->metrics[0].name);
  EXPECT_EQ("count(adopted)", result.config->metrics[0].expression);
  EXPECT_EQ("fraction", result.config->metrics[1].name);
  EXPECT_EQ("mean(adopted)", result.config->metrics[1].expression);
}
