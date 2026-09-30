#include <cstdint>
#include <string>

#include <gtest/gtest.h>

#include <entt/entt.hpp>
#include <yaml-cpp/yaml.h>

#include "components/BassParams.h"
#include "components/State.h"
#include "config/ConfigLoader.h"
#include "core/Phase.h"
#include "core/Reflection.h"
#include "plan/AggregationRegistry.h"
#include "plan/BuildPlan.h"
#include "plan/DescriptorRegistry.h"
#include "plan/Planner.h"

namespace
{

/// Компонент для проверки прав и конверсий: поля разных типов.
struct ProbeParams
{
  std::int64_t integer; ///< Целое поле: сюда проверяем усечение и диапазон.
  bool flag;            ///< Логическое поле: только true, false, 0 или 1.
  double writable;      ///< Вещественное поле, доступное записи.
  double readOnly;      ///< Вещественное поле только на чтение.
  double hidden;        ///< Поле с правом Write: конфиг пишет, метрики не читают.
}; // struct ProbeParams

/// Компонент с тем же именем поля, что у ProbeParams: проверяем неоднозначность.
struct TwinParams
{
  double writable; ///< Имя `writable` совпадает с полем ProbeParams.
}; // struct TwinParams

} // namespace

namespace abm::core
{

/// Описание ProbeParams для мета-механизмов.
template<>
struct Traits<ProbeParams>
{
  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<ProbeParams>()
      .data<&ProbeParams::integer>("integer"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite)
      .data<&ProbeParams::flag>("flag"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite)
      .data<&ProbeParams::writable>("writable"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite)
      .data<&ProbeParams::readOnly>("read_only"_hs).prop(ACCESS_PROP, FieldAccess::Read)
      .data<&ProbeParams::hidden>("hidden"_hs).prop(ACCESS_PROP, FieldAccess::Write);
  }
}; // struct Traits<ProbeParams>

/// Описание TwinParams для мета-механизмов.
template<>
struct Traits<TwinParams>
{
  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<TwinParams>().data<&TwinParams::writable>("writable"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite);
  }
}; // struct Traits<TwinParams>

} // namespace abm::core

namespace
{

/// Дескриптор модели «bass»: реальные компоненты и одна система.
abm::plan::ModelDescriptor bassDescriptor()
{
  return abm::plan::ModelDescriptor{
    .components = {abm::core::reflected<abm::components::State>(),
                   abm::core::reflected<abm::components::BassParams>()},
    .systems = {abm::plan::SystemDescriptor{"bass", abm::core::Phase::Decision, 0}},
    .buffered_components = {},
  };
}

/// Дескриптор модели для проверки конверсий и прав.
abm::plan::ModelDescriptor probeDescriptor()
{
  return abm::plan::ModelDescriptor{
    .components = {abm::core::reflected<ProbeParams>()},
    .systems = {},
    .buffered_components = {},
  };
}

/// Есть ли среди сообщений ошибка с таким путём по конфигу.
bool hasError(const abm::plan::PlanResult& result, const std::string& path)
{
  const std::string prefix = path + ": ";

  for(const abm::common::Message& message : result.messages)
  {
    if(message.level == abm::common::LogLevel::Error && message.text.starts_with(prefix))
      return true;
  }

  return false;
}

/// Есть ли среди сообщений предупреждение с таким путём по конфигу.
bool hasWarning(const abm::plan::PlanResult& result, const std::string& path)
{
  const std::string prefix = path + ": ";

  for(const abm::common::Message& message : result.messages)
  {
    if(message.level == abm::common::LogLevel::Warning && message.text.starts_with(prefix))
      return true;
  }

  return false;
}

/// Найти биндинг параметра по имени поля.
const abm::plan::Binding* bindingFor(const abm::plan::BuildPlan& plan, const std::string& field)
{
  const entt::id_type id = entt::hashed_string::value(field.data(), field.size());

  for(const abm::plan::Binding& binding : plan.bindings)
  {
    if(binding.field == id)
      return &binding;
  }

  return nullptr;
}

/// Найти метрик-биндинг по имени колонки.
const abm::plan::MetricBinding* metricFor(const abm::plan::BuildPlan& plan, const std::string& column)
{
  for(const abm::plan::MetricBinding& metric : plan.metrics)
  {
    if(metric.column == column)
      return &metric;
  }

  return nullptr;
}

/// @brief Планировщик над моделью «bass» с реестрами теста.
class PlanTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_descriptors.registerDescriptor("bass", bassDescriptor());
    m_descriptors.registerDescriptor("probe", probeDescriptor());
    abm::plan::registerBuiltinAggregations(m_aggregations);
  }

  abm::plan::PlanResult build(const std::string& yaml)
  {
    abm::config::ConfigLoader loader;
    const abm::config::LoadResult config = loader.load(YAML::Load(yaml));

    EXPECT_TRUE(config.config.has_value());

    if(!config.config.has_value())
      return {};

    abm::plan::Planner planner;
    return planner.build(*config.config, m_descriptors, m_aggregations);
  }

  abm::plan::DescriptorRegistry m_descriptors;
  abm::plan::AggregationRegistry m_aggregations;
}; // class PlanTest

/// @brief План Басса: компоненты, система в фазе решения, биндинги p и q.
TEST_F(PlanTest, BuildsPlanForBassDescriptor)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass, params: {p: 0.03, q: 0.38}}
agents: {count: 1000}
time: {steps: 100}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  const abm::plan::BuildPlan& plan = *result.plan;

  EXPECT_EQ(std::int64_t{1000}, plan.agentCount);
  EXPECT_EQ(std::int64_t{100}, plan.steps);

  ASSERT_EQ(2u, plan.components.size());
  EXPECT_EQ(entt::type_hash<abm::components::State>::value(), plan.components[0].id);
  EXPECT_EQ(entt::type_hash<abm::components::BassParams>::value(), plan.components[1].id);

  ASSERT_EQ(1u, plan.systems.size());
  EXPECT_EQ("bass", plan.systems[0].name);
  EXPECT_EQ(abm::core::Phase::Decision, plan.systems[0].phase);

  ASSERT_EQ(2u, plan.bindings.size());
  const abm::plan::Binding* p = bindingFor(plan, "p");
  const abm::plan::Binding* q = bindingFor(plan, "q");
  ASSERT_NE(nullptr, p);
  ASSERT_NE(nullptr, q);
  EXPECT_EQ(entt::type_hash<abm::components::BassParams>::value(), p->component);
  EXPECT_DOUBLE_EQ(0.03, p->value.cast<double>());
  EXPECT_DOUBLE_EQ(0.38, q->value.cast<double>());
  EXPECT_TRUE(plan.metrics.empty());
}

/// @brief Системы плана упорядочены по фазе, внутри фазы — по приоритету.
TEST_F(PlanTest, SortsSystemsByPhaseThenPriority)
{
  abm::plan::ModelDescriptor ordered = bassDescriptor();
  ordered.systems = {
    {"statistics", abm::core::Phase::Statistics, 0},
    {"decision_late", abm::core::Phase::Decision, 5},
    {"decision_early", abm::core::Phase::Decision, 1},
    {"parameter_update", abm::core::Phase::ParameterUpdate, 0},
  };
  m_descriptors.registerDescriptor("ordered", ordered);

  const abm::plan::PlanResult result = build(R"(
model: {type: ordered}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const auto& systems = result.plan->systems;
  ASSERT_EQ(4u, systems.size());
  EXPECT_EQ("parameter_update", systems[0].name);
  EXPECT_EQ("decision_early", systems[1].name);
  EXPECT_EQ("decision_late", systems[2].name);
  EXPECT_EQ("statistics", systems[3].name);
}

/// @brief Неизвестное имя модели — ошибка плана.
TEST_F(PlanTest, RejectsUnknownModelName)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: nope}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.type"));
}

/// @brief Неизвестный ключ параметра — ошибка плана.
TEST_F(PlanTest, RejectsUnknownParamKey)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass, params: {p: 0.03, z: 1}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.params.z"));
}

/// @brief Поле только на чтение конфигом не задаётся.
TEST_F(PlanTest, RejectsParamOnReadOnlyField)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: probe, params: {read_only: 0.5}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.params.read_only"));
}

/// @brief Одно имя поля у нескольких компонентов — ошибка с кандидатами.
TEST_F(PlanTest, RejectsAmbiguousParamField)
{
  abm::plan::ModelDescriptor twin = probeDescriptor();
  twin.components.push_back(abm::core::reflected<TwinParams>());
  m_descriptors.registerDescriptor("twin", twin);

  const abm::plan::PlanResult result = build(R"(
model: {type: twin, params: {writable: 1.0}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.params.writable"));
}

/// @brief Строка-выражение: слой выражений ещё не реализован.
TEST_F(PlanTest, RejectsExpressionStringParam)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass, params: {p: "0.03 + step"}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.params.p"));
}

/// @brief Целое значение принимается вещественным полем.
TEST_F(PlanTest, AcceptsIntegerForRealField)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass, params: {p: 0, q: 1}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* p = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, p);
  EXPECT_DOUBLE_EQ(0.0, p->value.cast<double>());
}

/// @brief Дробное значение усекается к нулю с предупреждением.
TEST_F(PlanTest, TruncatesRealToIntegerWithWarning)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: probe, params: {integer: 0.7}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  EXPECT_TRUE(hasWarning(result, "model.params.integer"));

  const abm::plan::Binding* integer = bindingFor(*result.plan, "integer");
  ASSERT_NE(nullptr, integer);
  EXPECT_EQ(std::int64_t{0}, integer->value.cast<std::int64_t>());
}

/// @brief Дробное вне диапазона целого поля — ошибка.
TEST_F(PlanTest, RejectsRealOutOfIntegerRange)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: probe, params: {integer: 1e30}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.params.integer"));
}

/// @brief В логическое поле принимаются только true, false, 0 и 1.
TEST_F(PlanTest, AcceptsZeroOneForBool)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: probe, params: {flag: 1}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* flag = bindingFor(*result.plan, "flag");
  ASSERT_NE(nullptr, flag);
  EXPECT_TRUE(flag->value.cast<bool>());
}

/// @brief Число, отличное от 0 и 1, в логическое поле не пишется.
TEST_F(PlanTest, RejectsNonBinaryNumberForBool)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: probe, params: {flag: 2}}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "model.params.flag"));
}

/// @brief Метрики резолвятся в поля с правом чтения.
TEST_F(PlanTest, ResolvesMetricsToBindings)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass}
agents: {count: 1000}
time: {steps: 100}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: adopted, type: count, params: {field: adopted}}
  - {name: fraction, type: share, params: {field: adopted}}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  ASSERT_EQ(2u, result.plan->metrics.size());

  const abm::plan::MetricBinding* adopted = metricFor(*result.plan, "adopted");
  const abm::plan::MetricBinding* fraction = metricFor(*result.plan, "fraction");
  ASSERT_NE(nullptr, adopted);
  ASSERT_NE(nullptr, fraction);

  EXPECT_EQ("count", adopted->aggregation);
  EXPECT_EQ(entt::type_hash<abm::components::State>::value(), adopted->component);
  EXPECT_EQ(entt::hashed_string::value("adopted"), adopted->field);
  EXPECT_EQ("share", fraction->aggregation);
}

/// @brief Неизвестная агрегация — ошибка плана.
TEST_F(PlanTest, RejectsUnknownAggregation)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: median_threshold, type: median, params: {field: adopted}}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "metrics[0].type"));
}

/// @brief Метрика по несуществующему полю — ошибка плана.
TEST_F(PlanTest, RejectsMetricOnUnknownField)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: bogus, type: count, params: {field: nope}}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "metrics[0].params.field"));
}

/// @brief Поле без права чтения метрикой не читается.
TEST_F(PlanTest, RejectsMetricOnWriteOnlyField)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: probe}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
metrics:
  - {name: hidden, type: sum, params: {field: hidden}}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "metrics[0].params.field"));
}

/// @brief Число агентов и шагов должно быть не меньше единицы.
TEST_F(PlanTest, RejectsNonPositiveAgentCountAndSteps)
{
  const abm::plan::PlanResult result = build(R"(
model: {type: bass}
agents: {count: 0}
time: {steps: 0}
output: {format: csv, path: out/bass.csv}
)");

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "agents.count"));
  EXPECT_TRUE(hasError(result, "time.steps"));
}

/// @brief Буферизуемые компоненты дескриптора попадают в план.
TEST_F(PlanTest, PassesBufferedComponentsIntoPlan)
{
  abm::plan::ModelDescriptor buffered = bassDescriptor();
  buffered.buffered_components = {abm::core::reflected<abm::components::State>().id};
  m_descriptors.registerDescriptor("buffered", buffered);

  const abm::plan::PlanResult result = build(R"(
model: {type: buffered}
agents: {count: 1}
time: {steps: 1}
output: {format: csv, path: out/bass.csv}
)");

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  ASSERT_EQ(1u, result.plan->buffered.size());
  EXPECT_EQ(entt::type_hash<abm::components::State>::value(), result.plan->buffered[0]);
}

} // namespace
