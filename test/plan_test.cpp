#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <entt/entt.hpp>

#include "components/BassParams.h"
#include "components/State.h"
#include "config/ConfigTypes.h"
#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"
#include "core/Phase.h"
#include "core/Reflection.h"
#include "core/System.h"
#include "plan/Planner.h"
#include "plan/SimulationPlan.h"

namespace
{

/// Компонент для проверки прав и конверсий: поля разных типов.
struct ProbeParams
{
  std::int64_t integer; ///< Целое поле: проверяем усечение и диапазон int64.
  std::int32_t narrow;  ///< Узкое целое: проверяем выход за диапазон int32.
  float single;         ///< Вещественное поле одинарной точности.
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

/// Пробная система: место в шаге объявлено внутри класса.
class ProbeSystem : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::Decision; ///< Фаза системы.
  static constexpr int PRIORITY = 0;                                     ///< Порядок внутри фазы.

  void run(abm::core::registry&) override
  {
  }
}; // class ProbeSystem

/// Конфиг модели с одним агентом и одним шагом: тест задаёт только то, что читает план.
abm::config::SimulationConfig configFor(const std::string& modelType)
{
  abm::config::SimulationConfig config;
  config.model.type = modelType;
  config.agents.count = 1;
  config.time.steps = 1;
  config.output.format = "csv";
  config.output.path = "out.csv";
  return config;
}

/// Добавить метрику по полю компонента.
void addMetric(abm::config::SimulationConfig& config, const std::string& column, const std::string& aggregation,
               const std::string& field)
{
  abm::config::Metric metric;
  metric.name = column;
  metric.type = aggregation;
  metric.param = field;

  config.metrics.push_back(std::move(metric));
}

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
      .data<&ProbeParams::narrow>("narrow"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite)
      .data<&ProbeParams::single>("single"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite)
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
abm::core::ModelDescriptor bassDescriptor()
{
  return abm::core::ModelDescriptor{
    .components = {abm::core::makeComponentDescriptor<abm::components::State>(),
                   abm::core::makeComponentDescriptor<abm::components::BassParams>()},
    .systems = {abm::core::makeSystemDescriptor<ProbeSystem>("bass")},
    .bufferedComponents = {},
  };
}

/// Дескриптор модели для проверки конверсий и прав.
abm::core::ModelDescriptor probeDescriptor()
{
  return abm::core::ModelDescriptor{
    .components = {abm::core::makeComponentDescriptor<ProbeParams>()},
    .systems = {},
    .bufferedComponents = {},
  };
}

/// Есть ли среди сообщений ошибка с такой меткой.
bool hasError(const abm::plan::PlanResult& result, const std::string& label)
{
  const std::string prefix = label + ": ";

  for(const abm::common::Message& message : result.messages)
  {
    if(message.level == abm::common::LogLevel::Error && message.text.starts_with(prefix))
      return true;
  }

  return false;
}

/// Есть ли среди сообщений предупреждение с такой меткой.
bool hasWarning(const abm::plan::PlanResult& result, const std::string& label)
{
  const std::string prefix = label + ": ";

  for(const abm::common::Message& message : result.messages)
  {
    if(message.level == abm::common::LogLevel::Warning && message.text.starts_with(prefix))
      return true;
  }

  return false;
}

/// Собрать спецификацию параметра из выражения и режима.
abm::config::Value paramSpec(std::string expression, std::string mode)
{
  std::map<std::string, abm::config::Value> spec;
  spec["value"] = abm::config::Value{std::move(expression)};
  spec["mode"] = abm::config::Value{std::move(mode)};

  return abm::config::Value{std::move(spec)};
}

/// Найти биндинг параметра по имени поля.
const abm::plan::Binding* bindingFor(const abm::plan::SimulationPlan& plan, const std::string& field)
{
  const entt::id_type id = entt::hashed_string::value(field.data(), field.size());

  for(const abm::plan::Binding& binding : plan.bindings)
  {
    if(binding.field == id)
      return &binding;
  }

  return nullptr;
}

/// Вычислить значение static-биндинга в тестовом контексте.
abm::core::Value bindingValue(const abm::plan::Binding& binding)
{
  struct Context final : abm::expr::EvalContext
  {
    abm::core::Value field(const abm::core::FieldReference&) const override
    {
      return abm::core::Value{0.0};
    }

    std::int64_t step() const override
    {
      return 0;
    }
  }; // struct Context

  return binding.expression->evaluate(Context{});
}

/// Найти метрик-биндинг по имени колонки.
const abm::plan::MetricBinding* metricFor(const abm::plan::SimulationPlan& plan, const std::string& column)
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
    m_descriptors.registerModelDescriptor("bass", bassDescriptor());
    m_descriptors.registerModelDescriptor("probe", probeDescriptor());
    abm::core::registerBuiltinAggregations(m_descriptors);
  }

  abm::plan::PlanResult build(const abm::config::SimulationConfig& config)
  {
    abm::plan::Planner planner;
    return planner.build(config, m_descriptors);
  }

  abm::core::DescriptorRegistry m_descriptors;
}; // class PlanTest

/// @brief План Басса: компоненты, система в фазе решения, биндинги p и q.
TEST_F(PlanTest, BuildsPlanForBassDescriptor)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = 0.03;
  config.model.params["q"] = 0.38;
  config.agents.count = 1000;
  config.time.steps = 100;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  const abm::plan::SimulationPlan& plan = *result.plan;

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
  EXPECT_DOUBLE_EQ(0.03, std::get<double>(bindingValue(*p)));
  EXPECT_DOUBLE_EQ(0.38, std::get<double>(bindingValue(*q)));
  EXPECT_TRUE(plan.metrics.empty());
}

/// @brief Сид из конфига переносится в план.
TEST_F(PlanTest, CopiesSeedFromConfigToPlan)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.seed = 42;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  EXPECT_EQ(std::uint64_t{42}, result.plan->seed);
}

/// @brief Системы плана упорядочены по фазе, внутри фазы — по приоритету.
TEST_F(PlanTest, SortsSystemsByPhaseThenPriority)
{
  abm::core::ModelDescriptor ordered = bassDescriptor();
  ordered.systems = {
    {"metrics", abm::core::Phase::Metrics, 0},
    {"decision_late", abm::core::Phase::Decision, 5},
    {"decision_early", abm::core::Phase::Decision, 1},
    {"parameter_update", abm::core::Phase::ParameterUpdate, 0},
  };
  m_descriptors.registerModelDescriptor("ordered", ordered);

  const abm::plan::PlanResult result = build(configFor("ordered"));

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const auto& systems = result.plan->systems;
  ASSERT_EQ(4u, systems.size());
  EXPECT_EQ("parameter_update", systems[0].name);
  EXPECT_EQ("decision_early", systems[1].name);
  EXPECT_EQ("decision_late", systems[2].name);
  EXPECT_EQ("metrics", systems[3].name);
}

/// @brief Неизвестное имя модели — ошибка плана.
TEST_F(PlanTest, RejectsUnknownModelName)
{
  const abm::plan::PlanResult result = build(configFor("nope"));

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "модель \"nope\""));
}

/// @brief Неизвестный ключ параметра — ошибка плана.
TEST_F(PlanTest, RejectsUnknownParamKey)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = 0.03;
  config.model.params["z"] = std::int64_t{1};

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"z\""));
}

/// @brief Поле только на чтение конфигом не задаётся.
TEST_F(PlanTest, RejectsParamOnReadOnlyField)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["read_only"] = 0.5;

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"read_only\""));
}

/// @brief Одно имя поля у нескольких компонентов — ошибка с кандидатами.
TEST_F(PlanTest, RejectsAmbiguousParamField)
{
  abm::core::ModelDescriptor twin = probeDescriptor();
  twin.components.push_back(abm::core::makeComponentDescriptor<TwinParams>());
  m_descriptors.registerModelDescriptor("twin", twin);

  abm::config::SimulationConfig config = configFor("twin");
  config.model.params["writable"] = 1.0;

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"writable\""));
}

/// @brief static-выражение с step отвергается.
TEST_F(PlanTest, RejectsStaticExpressionWithStep)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = std::string{"0.03 + step"};

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"p\""));
}

/// @brief static-выражение с полем отвергается.
TEST_F(PlanTest, RejectsStaticExpressionWithField)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["q"] = std::string{"q + 0.01"};

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"q\""));
}

/// @brief dynamic-выражение с step принимается.
TEST_F(PlanTest, AcceptsDynamicExpression)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = paramSpec("0.03 + 0.01*step", "dynamic");

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  EXPECT_EQ(abm::plan::BindingMode::Dynamic, binding->mode);
  EXPECT_TRUE(binding->expression->usesStep());
}

/// @brief Неизвестный режим — ошибка.
TEST_F(PlanTest, RejectsUnknownParamMode)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = paramSpec("0.03", "fast");

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"p\".mode"));
}

/// @brief Вызовы функций в ABM-14 ещё не поддерживаются.
TEST_F(PlanTest, RejectsFunctionCall)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = paramSpec("mean(adopted)", "dynamic");

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"p\""));
}

/// @brief Дробное значение усекается к нулю с предупреждением.
TEST_F(PlanTest, TruncatesRealToIntegerWithWarning)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["integer"] = 0.7;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  EXPECT_TRUE(hasWarning(result, "параметр \"integer\""));

  const abm::plan::Binding* integer = bindingFor(*result.plan, "integer");
  ASSERT_NE(nullptr, integer);
  EXPECT_EQ(std::int64_t{0}, std::get<std::int64_t>(bindingValue(*integer)));
}

/// @brief Целые принимаются узким целым полем на границах его диапазона.
TEST_F(PlanTest, AcceptsNarrowFieldBoundaries)
{
  abm::config::SimulationConfig high = configFor("probe");
  high.model.params["narrow"] = std::int64_t{std::numeric_limits<std::int32_t>::max()};

  const abm::plan::PlanResult highResult = build(high);

  ASSERT_FALSE(highResult.hasErrors());
  ASSERT_TRUE(highResult.plan.has_value());
  const abm::plan::Binding* highBinding = bindingFor(*highResult.plan, "narrow");
  ASSERT_NE(nullptr, highBinding);
  EXPECT_EQ(std::numeric_limits<std::int32_t>::max(),
            std::get<std::int64_t>(bindingValue(*highBinding)));

  abm::config::SimulationConfig low = configFor("probe");
  low.model.params["narrow"] = std::int64_t{std::numeric_limits<std::int32_t>::min()};

  const abm::plan::PlanResult lowResult = build(low);

  ASSERT_FALSE(lowResult.hasErrors());
  ASSERT_TRUE(lowResult.plan.has_value());
  const abm::plan::Binding* lowBinding = bindingFor(*lowResult.plan, "narrow");
  ASSERT_NE(nullptr, lowBinding);
  EXPECT_EQ(std::numeric_limits<std::int32_t>::min(),
            std::get<std::int64_t>(bindingValue(*lowBinding)));
}

/// @brief Целые принимаются целым полем на границах int64.
TEST_F(PlanTest, AcceptsInt64FieldBoundaries)
{
  abm::config::SimulationConfig high = configFor("probe");
  high.model.params["integer"] = std::numeric_limits<std::int64_t>::max();

  const abm::plan::PlanResult highResult = build(high);

  ASSERT_FALSE(highResult.hasErrors());
  ASSERT_TRUE(highResult.plan.has_value());
  const abm::plan::Binding* highBinding = bindingFor(*highResult.plan, "integer");
  ASSERT_NE(nullptr, highBinding);
  EXPECT_EQ(std::numeric_limits<std::int64_t>::max(),
            std::get<std::int64_t>(bindingValue(*highBinding)));

  abm::config::SimulationConfig low = configFor("probe");
  low.model.params["integer"] = std::numeric_limits<std::int64_t>::min();

  const abm::plan::PlanResult lowResult = build(low);

  ASSERT_FALSE(lowResult.hasErrors());
  ASSERT_TRUE(lowResult.plan.has_value());
  const abm::plan::Binding* lowBinding = bindingFor(*lowResult.plan, "integer");
  ASSERT_NE(nullptr, lowBinding);
  EXPECT_EQ(std::numeric_limits<std::int64_t>::min(),
            std::get<std::int64_t>(bindingValue(*lowBinding)));
}

/// @brief Целое вне диапазона узкого поля — ошибка сверху и снизу.
TEST_F(PlanTest, RejectsIntegerOutsideNarrowRange)
{
  abm::config::SimulationConfig above = configFor("probe");
  above.model.params["narrow"] = std::int64_t{3000000000};

  const abm::plan::PlanResult aboveResult = build(above);

  EXPECT_FALSE(aboveResult.plan.has_value());
  EXPECT_TRUE(hasError(aboveResult, "параметр \"narrow\""));

  abm::config::SimulationConfig below = configFor("probe");
  below.model.params["narrow"] = std::int64_t{-3000000000};

  const abm::plan::PlanResult belowResult = build(below);

  EXPECT_FALSE(belowResult.plan.has_value());
  EXPECT_TRUE(hasError(belowResult, "параметр \"narrow\""));
}

/// @brief Вещественное принимается полем одинарной точности.
TEST_F(PlanTest, AcceptsRealForFloatField)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["single"] = 0.5;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* single = bindingFor(*result.plan, "single");
  ASSERT_NE(nullptr, single);
  EXPECT_DOUBLE_EQ(0.5, std::get<double>(bindingValue(*single)));
}

/// @brief Логическое значение пишется в логическое поле.
TEST_F(PlanTest, AcceptsBooleanForBoolField)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["flag"] = true;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* flag = bindingFor(*result.plan, "flag");
  ASSERT_NE(nullptr, flag);
  EXPECT_TRUE(std::get<bool>(bindingValue(*flag)));
}

/// @brief Метрики резолвятся в поля с правом чтения.
TEST_F(PlanTest, ResolvesMetricsToBindings)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 1000;
  addMetric(config, "adopted", "count", "adopted");
  addMetric(config, "fraction", "mean", "adopted");

  const abm::plan::PlanResult result = build(config);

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
  EXPECT_EQ("mean", fraction->aggregation);
}

/// @brief Неизвестная агрегация — ошибка плана.
TEST_F(PlanTest, RejectsUnknownAggregation)
{
  abm::config::SimulationConfig config = configFor("bass");
  addMetric(config, "quantile_threshold", "quantile", "adopted");

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "метрика \"quantile_threshold\""));
}

/// @brief Метрика по несуществующему полю — ошибка плана.
TEST_F(PlanTest, RejectsMetricOnUnknownField)
{
  abm::config::SimulationConfig config = configFor("bass");
  addMetric(config, "bogus", "count", "nope");

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "метрика \"bogus\""));
}

/// @brief Поле без права чтения метрикой не читается.
TEST_F(PlanTest, RejectsMetricOnWriteOnlyField)
{
  abm::config::SimulationConfig config = configFor("probe");
  addMetric(config, "hidden", "sum", "hidden");

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "метрика \"hidden\""));
}

/// @brief Число агентов и шагов должно быть не меньше единицы.
TEST_F(PlanTest, RejectsNonPositiveAgentCountAndSteps)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 0;
  config.time.steps = 0;

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "число агентов"));
  EXPECT_TRUE(hasError(result, "число шагов"));
}

/// @brief Буферизуемые компоненты дескриптора попадают в план.
TEST_F(PlanTest, PassesBufferedComponentsIntoPlan)
{
  abm::core::ModelDescriptor buffered = bassDescriptor();
  buffered.bufferedComponents = {abm::core::makeComponentDescriptor<abm::components::State>().id};
  m_descriptors.registerModelDescriptor("buffered", buffered);

  const abm::plan::PlanResult result = build(configFor("buffered"));

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  ASSERT_EQ(1u, result.plan->buffered.size());
  EXPECT_EQ(entt::type_hash<abm::components::State>::value(), result.plan->buffered[0]);
}

/// @brief count и groups одновременно — ошибка плана.
TEST_F(PlanTest, RejectsCountAndGroupsTogether)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 10;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 10, .params = {}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "число агентов"));
}

/// @brief Неположительный размер группы — ошибка плана.
TEST_F(PlanTest, RejectsNonPositiveGroupCount)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 0;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 0, .params = {}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "agents.groups[0].count"));
}

/// @brief Имена групп должны быть уникальны.
TEST_F(PlanTest, RejectsDuplicateGroupName)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 0;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 1, .params = {}});
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 1, .params = {}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "agents.groups[1].name"));
}

/// @brief Группы задают общее число агентов суммой.
TEST_F(PlanTest, SumsGroupCountsIntoAgentCount)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 0;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "a", .count = 2, .params = {}});
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "b", .count = 3, .params = {}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  EXPECT_EQ(std::int64_t{5}, result.plan->agentCount);
}

/// @brief Неподдерживаемый формат вывода — ошибка плана.
TEST_F(PlanTest, RejectsUnsupportedOutputFormat)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.output.format = "json";

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "output.format"));
}

} // namespace
