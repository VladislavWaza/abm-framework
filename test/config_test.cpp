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
  const abm::config::ConfigLoader loader;
  return loader.load(YAML::Load(text));
}

/// Прочитать фикстуру из каталога данных.
abm::config::LoadResult loadFixture(const std::string& name)
{
  const abm::config::ConfigLoader loader;
  return loader.loadFile(std::string{ABM_TEST_DATA_DIR} + '/' + name);
}

/// Есть ли среди диагностик ошибка с таким путём по конфигу.
bool hasError(const abm::config::LoadResult& result, const std::string& key)
{
  for(const abm::config::Diagnostic& diagnostic : result.diagnostics)
  {
    if(diagnostic.severity == abm::config::Severity::Error && diagnostic.key == key)
      return true;
  }

  return false;
}

} // namespace

/// @brief Минимальный конфиг даёт модель, популяцию и горизонт, остальное — по умолчанию.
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
)");

  ASSERT_TRUE(result.config.has_value());
  const abm::config::SimulationConfig& config = *result.config;

  EXPECT_EQ("bass", config.model.type);
  ASSERT_EQ(1u, config.model.params.count("p"));
  EXPECT_EQ(abm::config::Value::Kind::Number, config.model.params.at("p").kind());
  EXPECT_DOUBLE_EQ(0.03, config.model.params.at("p").asNumber());
  EXPECT_DOUBLE_EQ(0.38, config.model.params.at("q").asNumber());
  EXPECT_EQ(std::int64_t{1000}, config.agents.count);
  EXPECT_EQ(std::int64_t{100}, config.time.steps);
  EXPECT_EQ(std::int64_t{0}, config.seed);
  EXPECT_FALSE(config.output.has_value());
  EXPECT_TRUE(config.statistics.empty());
  EXPECT_FALSE(result.hasErrors());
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
)");

  ASSERT_TRUE(result.config.has_value());
  const auto& params = result.config->model.params;

  EXPECT_EQ(abm::config::Value::Kind::Integer, params.at("p").kind());
  EXPECT_EQ(std::int64_t{3}, params.at("p").asInteger());
  EXPECT_EQ(abm::config::Value::Kind::Number, params.at("q").kind());
  EXPECT_EQ(abm::config::Value::Kind::Boolean, params.at("flag").kind());
  EXPECT_TRUE(params.at("flag").asBoolean());
  EXPECT_EQ(abm::config::Value::Kind::Text, params.at("label").kind());
  EXPECT_EQ("0.7", params.at("label").asText());
  EXPECT_EQ(abm::config::Value::Kind::List, params.at("weights").kind());
  EXPECT_EQ(2u, params.at("weights").asList().size());
  EXPECT_EQ(abm::config::Value::Kind::Map, params.at("nested").kind());
  EXPECT_EQ(abm::config::Value::Kind::Text, params.at("nested").asMap().at("field").kind());
}

/// @brief Неизвестный блок верхнего уровня — ошибка с путём по конфигу.
TEST(Config, RejectsUnknownTopLevelBlock)
{
  const abm::config::LoadResult result = loadText(R"(
network: {type: small_world}
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasError(result, "network"));
}

/// @brief Неизвестный ключ внутри блока — ошибка.
TEST(Config, RejectsUnknownKeyInsideBlock)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1, groups: {}}
time: {steps: 1}
)");

  EXPECT_TRUE(hasError(result, "agents.groups"));
}

/// @brief Неизвестный ключ в узле-механизме — ошибка.
TEST(Config, RejectsUnknownKeyInSpecNode)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass, weight: 0.7}
agents: {count: 1}
time: {steps: 1}
)");

  EXPECT_TRUE(hasError(result, "model.weight"));
}

/// @brief Узел-механизм без имени механизма не принимается.
TEST(Config, RequiresSpecType)
{
  const abm::config::LoadResult result = loadText(R"(
model: {params: {p: 0.03}}
agents: {count: 1}
time: {steps: 1}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasError(result, "model.type"));
}

/// @brief Каждый обязательный блок сообщается отдельно.
TEST(Config, RequiresMandatoryBlocks)
{
  const abm::config::LoadResult result = loadText("seed: 7\n");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasError(result, "model"));
  EXPECT_TRUE(hasError(result, "agents"));
  EXPECT_TRUE(hasError(result, "time"));
}

/// @brief Значения нецелых типов не принимаются там, где ожидается целое.
TEST(Config, RejectsNonIntegerValues)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: "много"}
time: {steps: 1.5}
seed: 1.5
)");

  EXPECT_TRUE(hasError(result, "agents.count"));
  EXPECT_TRUE(hasError(result, "time.steps"));
  EXPECT_TRUE(hasError(result, "seed"));
}

/// @brief Число агентов и шагов должно быть не меньше единицы.
TEST(Config, RejectsNonPositiveCounts)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 0}
time: {steps: -5}
)");

  EXPECT_TRUE(hasError(result, "agents.count"));
  EXPECT_TRUE(hasError(result, "time.steps"));
}

/// @brief Блок output задаёт формат и путь; формат по умолчанию — csv.
TEST(Config, ReadsOutputBlock)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {path: out/bass.csv}
)");

  ASSERT_TRUE(result.config.has_value());
  ASSERT_TRUE(result.config->output.has_value());
  EXPECT_EQ("csv", result.config->output->format);
  EXPECT_EQ("out/bass.csv", result.config->output->path);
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

  EXPECT_TRUE(hasError(result, "output.path"));
}

/// @brief Метрики статистики читаются в том же порядке, что заданы.
TEST(Config, ReadsStatisticsMetrics)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
statistics:
  - {name: adopted, type: count, params: {field: adopted}}
  - {name: fraction, type: share, params: {field: adopted}}
)");

  ASSERT_TRUE(result.config.has_value());
  ASSERT_EQ(2u, result.config->statistics.size());
  EXPECT_EQ("adopted", result.config->statistics[0].name);
  EXPECT_EQ("count", result.config->statistics[0].aggregate.type);
  EXPECT_EQ("adopted", result.config->statistics[0].aggregate.params.at("field").asText());
  EXPECT_EQ("fraction", result.config->statistics[1].name);
  EXPECT_EQ("share", result.config->statistics[1].aggregate.type);
}

/// @brief Метрика без имени колонки не принимается.
TEST(Config, RequiresMetricName)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
statistics:
  - {type: count, params: {field: adopted}}
)");

  EXPECT_TRUE(hasError(result, "statistics[0].name"));
}

/// @brief Имена метрик должны различаться: иначе колонки не различить.
TEST(Config, RejectsDuplicateMetricNames)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
statistics:
  - {name: adopted, type: count}
  - {name: adopted, type: share}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasError(result, "statistics[1].name"));
}

/// @brief Список метрик не принимается вместо словаря.
TEST(Config, RejectsStatisticsThatIsNotAList)
{
  const abm::config::LoadResult result = loadText(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
statistics: {name: adopted}
)");

  EXPECT_TRUE(hasError(result, "statistics"));
}

/// @brief Сообщаются все ошибки сразу, а не первая.
TEST(Config, CollectsAllErrors)
{
  const abm::config::LoadResult result = loadText(R"(
agents: {count: 1, foo: 1}
time: {steps: "abc"}
)");

  EXPECT_FALSE(result.config.has_value());
  EXPECT_TRUE(hasError(result, "model"));
  EXPECT_TRUE(hasError(result, "agents.foo"));
  EXPECT_TRUE(hasError(result, "time.steps"));
  EXPECT_EQ(3u, result.diagnostics.size());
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
  ASSERT_FALSE(result.diagnostics.empty());
  EXPECT_EQ(abm::config::Severity::Error, result.diagnostics.front().severity);
}

/// @brief Отсутствующий файл сообщается ошибкой, а не исключением.
TEST(Config, ReportsMissingFileAsError)
{
  const abm::config::LoadResult result = loadFixture("nosuch.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_FALSE(result.diagnostics.empty());
  EXPECT_EQ(abm::config::Severity::Error, result.diagnostics.front().severity);
}

/// @brief Документ без блоков (файл из одних комментариев) — ошибка о словаре блоков.
TEST(Config, RejectsDocumentWithoutBlocks)
{
  const abm::config::LoadResult result = loadFixture("noBlocks.yaml");

  EXPECT_FALSE(result.config.has_value());
  ASSERT_EQ(1u, result.diagnostics.size());
  EXPECT_EQ(abm::config::Severity::Error, result.diagnostics.front().severity);
  EXPECT_TRUE(result.diagnostics.front().key.empty());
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
  ASSERT_TRUE(result.config->output.has_value());
  EXPECT_EQ("out/bass.csv", result.config->output->path);
  ASSERT_EQ(2u, result.config->statistics.size());
  EXPECT_EQ("adopted", result.config->statistics[0].name);
  EXPECT_EQ("fraction", result.config->statistics[1].name);
}
