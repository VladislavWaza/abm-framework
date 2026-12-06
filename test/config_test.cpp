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

/// @brief Обязательные блоки читаются, остальное — по умолчанию.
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
  EXPECT_EQ(std::int64_t{0}, config.seed);
  EXPECT_EQ("csv", config.output.format);
  EXPECT_EQ("out/bass.csv", config.output.path);
  EXPECT_TRUE(config.metrics.empty());
  EXPECT_FALSE(result.hasErrors());
}

/// @brief Группы агентов и сеть читаются как сырое дерево значений.
TEST(Config, LoadsGroupsAndNetworkStructure)
{
  const abm::config::LoadResult result = loadText(R"YAML(
model:
  type: bass
  params:
    p: 0.03
    q: {value: "0.38", mode: static}
agents:
  groups:
    - name: innovators
      count: 100
      params:
        p: {value: "normal(0.03, 0.01)", mode: static}
    - name: imitators
      count: 900
      params:
        q: {value: "0.38 + 0.01*step", mode: dynamic}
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
  EXPECT_EQ("dynamic", config.agents.groups[1].params.at("q").asMap().at("mode").asText());
  ASSERT_TRUE(config.network.has_value());
  EXPECT_EQ("er", config.network->type);
  EXPECT_EQ(abm::config::Value::Type::Integer, config.network->params.at("mean_degree").type());
}

/// @brief Загрузчик принимает семантически неверные значения: их проверяет Planner.
TEST(Config, AcceptsSemanticallyInvalidValues)
{
  const abm::config::LoadResult result = loadText(R"(
model:
  type: bass
  params:
    p: {value: 0.03, mode: fast}
agents:
  count: 10
  groups:
    - {name: g, count: 10, params: {p: {value: 1, extra: 2}}}
network: {type: er, params: {x: 1}}
time: {steps: 1}
output: {format: json, path: out/result.json}
)");

  ASSERT_TRUE(result.config.has_value());
  EXPECT_FALSE(result.hasErrors());
}

/// @brief Пустой текст структурно недопустим.
TEST(Config, RejectsEmptyText)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: ""}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "model.type"));
}

/// @brief Группа без count — структурная ошибка.
TEST(Config, RejectsGroupWithoutCount)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents:
  groups:
    - {name: g}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "agents.groups[0].count"));
}

/// @brief groups должен быть списком.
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

/// @brief network требует type.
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

/// @brief params сети должен быть словарём.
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

/// @brief Значение из конфига сохраняется деревом: числа, строка, список и словарь.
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

/// @brief Неизвестный блок верхнего уровня — ошибка с путём по конфигу.
TEST(Config, RejectsUnknownTopLevelBlock)
{
  const abm::config::LoadResult result = loadText(R"(
memory: {type: small_world}
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "memory"));
}

/// @brief Неизвестный ключ внутри группы — ошибка.
TEST(Config, RejectsUnknownKeyInGroup)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents:
  groups:
    - {name: g, count: 1, weight: 2}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "agents.groups[0].weight"));
}

/// @brief Неизвестный ключ в узле — ошибка.
TEST(Config, RejectsUnknownKeyInNode)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass, weight: 0.7}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "model.weight"));
}

/// @brief Узел без имени не принимается.
TEST(Config, RequiresNodeType)
{
  const abm::config::LoadResult result = loadText(R"(
model: {params: {p: 0.03}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "model.type"));
}

/// @brief Каждый обязательный блок сообщается отдельно.
TEST(Config, RequiresMandatoryBlocks)
{
  const abm::config::LoadResult result = loadText("seed: 7\n");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "model"));
  EXPECT_TRUE(hasMessage(result, "agents"));
  EXPECT_TRUE(hasMessage(result, "time"));
}

/// @brief Значения нецелых типов не принимаются там, где ожидается целое.
TEST(Config, RejectsNonIntegerValues)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: "много"}
time: {steps: 1.5}
seed: 1.5
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "agents.count"));
  EXPECT_TRUE(hasMessage(result, "time.steps"));
  EXPECT_TRUE(hasMessage(result, "seed"));
}

/// @brief Блок output задаёт формат и путь.
TEST(Config, ReadsOutputBlock)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_TRUE(result.config.has_value());
  EXPECT_EQ("csv", result.config->output.format);
  EXPECT_EQ("out/bass.csv", result.config->output.path);
}

/// @brief Путь обязателен, если блок output задан.
TEST(Config, RequiresOutputPath)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv}
)");

  EXPECT_TRUE(hasMessage(result, "output.path"));
}

/// @brief Формат обязателен, если блок output задан.
TEST(Config, RequiresOutputFormat)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {path: out/bass.csv}
)");

  EXPECT_TRUE(hasMessage(result, "output.format"));
}

/// @brief Метрики читаются в том же порядке, что заданы.
TEST(Config, ReadsMetrics)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted, type: count, param: adopted}
  - {name: fraction, type: mean, param: adopted}
)");

  ASSERT_TRUE(result.config.has_value());
  ASSERT_EQ(2u, result.config->metrics.size());
  EXPECT_EQ("adopted", result.config->metrics[0].name);
  EXPECT_EQ("count", result.config->metrics[0].type);
  EXPECT_EQ("adopted", result.config->metrics[0].param);
  EXPECT_EQ("fraction", result.config->metrics[1].name);
  EXPECT_EQ("mean", result.config->metrics[1].type);
  EXPECT_EQ("adopted", result.config->metrics[1].param);
}

/// @brief Метрика без имени колонки не принимается.
TEST(Config, RequiresMetricName)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {type: count, param: adopted}
)");

  EXPECT_TRUE(hasMessage(result, "metrics[0].name"));
}

/// @brief Метрика без поля-параметра не принимается.
TEST(Config, RequiresMetricParam)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted, type: count}
)");

  EXPECT_TRUE(hasMessage(result, "metrics[0].param"));
}

/// @brief Имена метрик должны различаться: иначе колонки не различить.
TEST(Config, RejectsDuplicateMetricNames)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted, type: count, param: adopted}
  - {name: adopted, type: mean, param: adopted}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasMessage(result, "metrics[1].name"));
}

/// @brief Метрики задаются списком, а не словарём.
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

/// @brief Сообщаются все ошибки сразу, а не первая.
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

/// @brief Корень конфига — словарь блоков, а не что-то другое.
TEST(Config, RejectsNonMapRoot)
{
  EXPECT_FALSE(loadText("- a\n- b\n").config.has_value());
  EXPECT_FALSE(loadText("42\n").config.has_value());
}

/// @brief Синтаксически битый YAML сообщается ошибкой, а не исключением.
TEST(Config, ReportsBrokenYamlAsError)
{
  const abm::config::LoadResult result = loadFixture("broken.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_FALSE(result.messages.empty());
  EXPECT_EQ(abm::common::LogLevel::Error, result.messages.front().level);
}

/// @brief Отсутствующий файл сообщается ошибкой, а не исключением.
TEST(Config, ReportsMissingFileAsError)
{
  const abm::config::LoadResult result = loadFixture("nosuch.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_FALSE(result.messages.empty());
  EXPECT_EQ(abm::common::LogLevel::Error, result.messages.front().level);
}

/// @brief Документ без блоков (файл из одних комментариев) — ошибка о словаре блоков.
TEST(Config, RejectsDocumentWithoutBlocks)
{
  const abm::config::LoadResult result = loadFixture("noBlocks.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_EQ(1u, result.messages.size());
  EXPECT_EQ(abm::common::LogLevel::Error, result.messages.front().level);
  EXPECT_EQ("конфиг должен быть словарём блоков", result.messages.front().text);
}

/// @brief Конфиг из файла читается целиком: блоки, вывод и метрики.
TEST(Config, LoadsFullFixture)
{
  const abm::config::LoadResult result = loadFixture("full.yaml");

  ASSERT_TRUE(result.config.has_value());
  EXPECT_EQ("bass", result.config->model.type);
  EXPECT_EQ(std::int64_t{10000}, result.config->agents.count);
  EXPECT_EQ(std::int64_t{200}, result.config->time.steps);
  EXPECT_EQ(std::int64_t{42}, result.config->seed);
  EXPECT_EQ("out/bass.csv", result.config->output.path);
  ASSERT_EQ(2u, result.config->metrics.size());
  EXPECT_EQ("adopted", result.config->metrics[0].name);
  EXPECT_EQ("count", result.config->metrics[0].type);
  EXPECT_EQ("adopted", result.config->metrics[0].param);
  EXPECT_EQ("fraction", result.config->metrics[1].name);
  EXPECT_EQ("mean", result.config->metrics[1].type);
  EXPECT_EQ("adopted", result.config->metrics[1].param);
}
