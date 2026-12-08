#include <cstddef>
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
#include "expr/BuiltinExpressions.h"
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

/// Добавить метрику с выражением.
void addMetric(abm::config::SimulationConfig& config, const std::string& column, const std::string& expression)
{
  abm::config::Metric metric;
  metric.name = column;
  metric.expression = expression;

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

    auto factory = entt::meta<ProbeParams>();
    registerField<ProbeParams, &ProbeParams::integer>(factory, "integer"_hs, FieldAccess::ReadWrite);
    registerField<ProbeParams, &ProbeParams::narrow>(factory, "narrow"_hs, FieldAccess::ReadWrite);
    registerField<ProbeParams, &ProbeParams::single>(factory, "single"_hs, FieldAccess::ReadWrite);
    registerField<ProbeParams, &ProbeParams::flag>(factory, "flag"_hs, FieldAccess::ReadWrite);
    registerField<ProbeParams, &ProbeParams::writable>(factory, "writable"_hs, FieldAccess::ReadWrite);
    registerField<ProbeParams, &ProbeParams::readOnly>(factory, "read_only"_hs, FieldAccess::Read);
    registerField<ProbeParams, &ProbeParams::hidden>(factory, "hidden"_hs, FieldAccess::Write);
  }
}; // struct Traits<ProbeParams>

/// Описание TwinParams для мета-механизмов.
template<>
struct Traits<TwinParams>
{
  static void reflect()
  {
    using namespace entt::literals;

    auto factory = entt::meta<TwinParams>();
    registerField<TwinParams, &TwinParams::writable>(factory, "writable"_hs, FieldAccess::ReadWrite);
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

/// Спецификация параметра: начальное значение и/или правило обновления.
abm::config::Value param(std::optional<abm::config::Value> initial = std::nullopt,
                         std::optional<abm::config::Value> update = std::nullopt)
{
  std::map<std::string, abm::config::Value> spec;

  if(initial)
    spec["initial"] = std::move(*initial);

  if(update)
    spec["update"] = std::move(*update);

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

/// Вычислить выражение в тестовом контексте.
abm::core::Value expressionValue(const std::shared_ptr<const abm::expr::Expression>& expression)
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

    abm::core::Value aggregate(const abm::core::AggregationDescriptor&, const abm::core::FieldReference&,
                               const entt::meta_type&) const override
    {
      return abm::core::Value{0.0};
    }

    abm::common::Random* rng() override
    {
      return nullptr;
    }
  }; // struct Context

  Context context;
  return expression->evaluate(context);
}

/// Вычислить начальное значение биндинга в тестовом контексте.
abm::core::Value bindingValue(const abm::plan::Binding& binding)
{
  return expressionValue(binding.initial);
}

/// Функция-заглушка: возвращает первый аргумент.
abm::core::Value identityFunction(const abm::core::FunctionArguments arguments)
{
  return arguments.front();
}

/// Распределение-заглушка: всегда 1.0.
abm::core::Value constantSample(const abm::core::FunctionArguments, abm::common::Random&)
{
  return 1.0;
}

/// Функция суммы всех аргументов.
abm::core::Value sumArguments(const abm::core::FunctionArguments arguments)
{
  std::int64_t sum = 0;

  for(const abm::core::Value& value : arguments)
    sum += abm::core::toInteger(value);

  return sum;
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
    abm::expr::registerBuiltinExpressions(m_descriptors);
  }

  abm::plan::PlanResult build(const abm::config::SimulationConfig& config)
  {
    abm::plan::Planner planner;
    return planner.build(config, m_descriptors);
  }

  abm::core::DescriptorRegistry m_descriptors;
}; // class PlanTest

// план Басса: компоненты, система в фазе решения, биндинги p и q.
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

// мастер-сид переносится в план, сиды потоков — по именам.
TEST_F(PlanTest, AppliesRandomSeeds)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.random["master_seed"] = std::int64_t{42};
  config.random["topology"] = std::int64_t{1001};
  config.random["parameter_updates"] = std::int64_t{7};

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  EXPECT_EQ(std::uint64_t{42}, result.plan->seed);

  const abm::common::StreamSeedOverrides& seeds = result.plan->streamSeeds;
  ASSERT_TRUE(seeds[static_cast<std::size_t>(abm::common::RandomStream::Topology)].has_value());
  EXPECT_EQ(std::uint64_t{1001},
            *seeds[static_cast<std::size_t>(abm::common::RandomStream::Topology)]);
  EXPECT_EQ(std::uint64_t{7},
            *seeds[static_cast<std::size_t>(abm::common::RandomStream::ParameterUpdates)]);
  EXPECT_FALSE(seeds[static_cast<std::size_t>(abm::common::RandomStream::Behaviour)].has_value());
}

// ошибки блока random: неизвестный поток, нецелое и отрицательное значение.
TEST_F(PlanTest, RejectsBadRandomBlock)
{
  abm::config::SimulationConfig unknown = configFor("bass");
  unknown.random["weather"] = std::int64_t{1};

  const abm::plan::PlanResult unknownResult = build(unknown);

  EXPECT_FALSE(unknownResult.plan.has_value());
  EXPECT_TRUE(hasError(unknownResult, "random.weather"));

  abm::config::SimulationConfig fractional = configFor("bass");
  fractional.random["master_seed"] = 1.5;

  const abm::plan::PlanResult fractionalResult = build(fractional);

  EXPECT_FALSE(fractionalResult.plan.has_value());
  EXPECT_TRUE(hasError(fractionalResult, "random.master_seed"));

  abm::config::SimulationConfig negative = configFor("bass");
  negative.random["behaviour"] = std::int64_t{-1};

  const abm::plan::PlanResult negativeResult = build(negative);

  EXPECT_FALSE(negativeResult.plan.has_value());
  EXPECT_TRUE(hasError(negativeResult, "random.behaviour"));
}

// системы плана упорядочены по фазе, внутри фазы — по приоритету.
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

// неизвестное имя модели — ошибка плана.
TEST_F(PlanTest, RejectsUnknownModelName)
{
  const abm::plan::PlanResult result = build(configFor("nope"));

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "модель \"nope\""));
}

// неизвестный ключ параметра — ошибка плана.
TEST_F(PlanTest, RejectsUnknownParamKey)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = 0.03;
  config.model.params["z"] = std::int64_t{1};

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"z\""));
}

// поле только на чтение конфигом не задаётся.
TEST_F(PlanTest, RejectsParamOnReadOnlyField)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["read_only"] = 0.5;

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"read_only\""));
}

// одно имя поля у нескольких компонентов — ошибка с кандидатами.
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

// начальное значение не может зависеть от рантайма: step или поля.
TEST_F(PlanTest, RejectsInitialDependingOnRuntime)
{
  abm::config::SimulationConfig withStep = configFor("bass");
  withStep.model.params["p"] = std::string{"0.03 + step"};

  const abm::plan::PlanResult stepResult = build(withStep);

  EXPECT_FALSE(stepResult.plan.has_value());
  EXPECT_TRUE(hasError(stepResult, "параметр \"p\""));

  abm::config::SimulationConfig withField = configFor("bass");
  withField.model.params["q"] = std::string{"q + 0.01"};

  const abm::plan::PlanResult fieldResult = build(withField);

  EXPECT_FALSE(fieldResult.plan.has_value());
  EXPECT_TRUE(hasError(fieldResult, "параметр \"q\""));
}

// правило обновления может использовать step.
TEST_F(PlanTest, AcceptsUpdateExpression)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = param(std::nullopt, abm::config::Value{std::string{"0.03 + 0.01*step"}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->update);
  EXPECT_TRUE(binding->update->usesStep());
}

// спецификация параметра принимает только initial и update, и хотя бы одно из них.
TEST_F(PlanTest, RejectsBadParamSpecification)
{
  abm::config::SimulationConfig unknown = configFor("bass");

  std::map<std::string, abm::config::Value> withValue;
  withValue["value"] = abm::config::Value{0.03};
  unknown.model.params["p"] = abm::config::Value{std::move(withValue)};

  const abm::plan::PlanResult unknownResult = build(unknown);

  EXPECT_FALSE(unknownResult.plan.has_value());
  EXPECT_TRUE(hasError(unknownResult, "параметр \"p\".value"));

  abm::config::SimulationConfig empty = configFor("bass");
  empty.model.params["p"] = abm::config::Value{std::map<std::string, abm::config::Value>{}};

  const abm::plan::PlanResult emptyResult = build(empty);

  EXPECT_FALSE(emptyResult.plan.has_value());
  EXPECT_TRUE(hasError(emptyResult, "параметр \"p\""));
}

// агрегация по полю принимается в правиле обновления.
TEST_F(PlanTest, AcceptsAggregateCall)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = param(std::nullopt, abm::config::Value{std::string{"mean(adopted)"}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->update);
  EXPECT_TRUE(binding->update->usesAggregates());
}

// ошибки вызова: неизвестное имя, неверное число аргументов, агрегат без поля.
TEST_F(PlanTest, RejectsBadCalls)
{
  abm::config::SimulationConfig unknown = configFor("bass");
  unknown.model.params["p"] = param(std::nullopt, abm::config::Value{std::string{"nonsense(adopted)"}});

  const abm::plan::PlanResult unknownResult = build(unknown);

  EXPECT_FALSE(unknownResult.plan.has_value());
  EXPECT_TRUE(hasError(unknownResult, "параметр \"p\""));

  abm::config::SimulationConfig arity = configFor("bass");
  arity.model.params["p"] = param(std::nullopt, abm::config::Value{std::string{"normal(1)"}});

  const abm::plan::PlanResult arityResult = build(arity);

  EXPECT_FALSE(arityResult.plan.has_value());
  EXPECT_TRUE(hasError(arityResult, "параметр \"p\""));

  abm::config::SimulationConfig aggregate = configFor("bass");
  aggregate.model.params["p"] = param(std::nullopt, abm::config::Value{std::string{"mean(1)"}});

  const abm::plan::PlanResult aggregateResult = build(aggregate);

  EXPECT_FALSE(aggregateResult.plan.has_value());
  EXPECT_TRUE(hasError(aggregateResult, "параметр \"p\""));
}

// выражение не читает поле, у которого есть только право записи.
TEST_F(PlanTest, RejectsExpressionOnWriteOnlyField)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["writable"] =
    param(std::nullopt, abm::config::Value{std::string{"hidden + 1.0"}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"writable\""));
}

// скаляр приводится к типу поля: дробное в целое с усечением, float, bool.
TEST_F(PlanTest, ConvertsScalarToFieldType)
{
  abm::config::SimulationConfig config = configFor("probe");
  config.model.params["integer"] = 0.7;
  config.model.params["single"] = 0.5;
  config.model.params["flag"] = true;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());
  EXPECT_TRUE(hasWarning(result, "параметр \"integer\""));

  const abm::plan::Binding* integer = bindingFor(*result.plan, "integer");
  const abm::plan::Binding* single = bindingFor(*result.plan, "single");
  const abm::plan::Binding* flag = bindingFor(*result.plan, "flag");
  ASSERT_NE(nullptr, integer);
  ASSERT_NE(nullptr, single);
  ASSERT_NE(nullptr, flag);
  EXPECT_EQ(std::int64_t{0}, std::get<std::int64_t>(bindingValue(*integer)));
  EXPECT_DOUBLE_EQ(0.5, std::get<double>(bindingValue(*single)));
  EXPECT_TRUE(std::get<bool>(bindingValue(*flag)));
}

// целые принимаются на границах диапазона поля: int32 и int64.
TEST_F(PlanTest, AcceptsIntegralFieldBoundaries)
{
  struct Case
  {
    const char* field;
    std::int64_t value;
  }; // struct Case

  const Case cases[] = {
    {"narrow", std::numeric_limits<std::int32_t>::max()},
    {"narrow", std::numeric_limits<std::int32_t>::min()},
    {"integer", std::numeric_limits<std::int64_t>::max()},
    {"integer", std::numeric_limits<std::int64_t>::min()},
  };

  for(const Case& item : cases)
  {
    abm::config::SimulationConfig config = configFor("probe");
    config.model.params[item.field] = item.value;

    const abm::plan::PlanResult result = build(config);

    ASSERT_FALSE(result.hasErrors()) << item.field;
    ASSERT_TRUE(result.plan.has_value());
    const abm::plan::Binding* binding = bindingFor(*result.plan, item.field);
    ASSERT_NE(nullptr, binding);
    EXPECT_EQ(item.value, std::get<std::int64_t>(bindingValue(*binding)));
  }
}

// целое вне диапазона узкого поля — ошибка сверху и снизу.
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

// метрики компилируются в выражения над агрегатами.
TEST_F(PlanTest, ResolvesMetricsToBindings)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 1000;
  addMetric(config, "adopted", "count(adopted)");
  addMetric(config, "fraction", "mean(adopted)");

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors()) << (result.messages.empty() ? std::string{} : result.messages.front().text);
  ASSERT_TRUE(result.plan.has_value());
  ASSERT_EQ(2u, result.plan->metrics.size());

  const abm::plan::MetricBinding* adopted = metricFor(*result.plan, "adopted");
  const abm::plan::MetricBinding* fraction = metricFor(*result.plan, "fraction");
  ASSERT_NE(nullptr, adopted);
  ASSERT_NE(nullptr, fraction);

  EXPECT_TRUE(adopted->expression->usesAggregates());
  EXPECT_TRUE(fraction->expression->usesAggregates());
  EXPECT_FALSE(adopted->expression->usesFields());
}

// ошибки метрики: неизвестный агрегат, поле агента, распределение.
TEST_F(PlanTest, RejectsMetricErrors)
{
  abm::config::SimulationConfig unknownAggregate = configFor("bass");
  addMetric(unknownAggregate, "quantile_threshold", "quantile(adopted)");

  const abm::plan::PlanResult aggregateResult = build(unknownAggregate);

  EXPECT_FALSE(aggregateResult.plan.has_value());
  EXPECT_TRUE(hasError(aggregateResult, "метрика \"quantile_threshold\""));

  abm::config::SimulationConfig field = configFor("bass");
  addMetric(field, "bogus", "adopted");

  const abm::plan::PlanResult fieldResult = build(field);

  EXPECT_FALSE(fieldResult.plan.has_value());
  EXPECT_TRUE(hasError(fieldResult, "метрика \"bogus\""));

  abm::config::SimulationConfig distribution = configFor("bass");
  addMetric(distribution, "random_share", "normal(0.5, 0.1)");

  const abm::plan::PlanResult distributionResult = build(distribution);

  EXPECT_FALSE(distributionResult.plan.has_value());
  EXPECT_TRUE(hasError(distributionResult, "метрика \"random_share\""));
}

// число агентов и шагов должно быть не меньше единицы.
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

// буферизуемые компоненты дескриптора попадают в план.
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

// count и groups одновременно — ошибка плана.
TEST_F(PlanTest, RejectsCountAndGroupsTogether)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 10;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 10, .params = {}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "число агентов"));
}

// неположительный размер группы — ошибка плана.
TEST_F(PlanTest, RejectsNonPositiveGroupCount)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 0;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 0, .params = {}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "agents.groups[0].count"));
}

// имена групп должны быть уникальны.
TEST_F(PlanTest, RejectsDuplicateGroupName)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.agents.count = 0;
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 1, .params = {}});
  config.agents.groups.push_back(abm::config::AgentGroupConfig{.name = "g", .count = 1, .params = {}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "agents.groups[1].name"));
}

// группы задают общее число агентов суммой.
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

// неподдерживаемый формат вывода — ошибка плана.
TEST_F(PlanTest, RejectsUnsupportedOutputFormat)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.output.format = "json";

  const abm::plan::PlanResult result = build(config);

  EXPECT_TRUE(hasError(result, "output.format"));
}

// скаляр задаёт только начальное значение и приводится к типу поля.
TEST_F(PlanTest, KeepsScalarAsInitial)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = 0.25;

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  EXPECT_EQ(nullptr, binding->update);
  ASSERT_NE(nullptr, binding->initial);
  EXPECT_DOUBLE_EQ(0.25, std::get<double>(bindingValue(*binding)));
}

} // namespace

// initial и update задаются вместе: значение при сборке и правило на шаге.
TEST_F(PlanTest, AcceptsInitialAndUpdate)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["q"] =
    param(abm::config::Value{0.5}, abm::config::Value{std::string{"q + 0.1"}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "q");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->initial);
  ASSERT_NE(nullptr, binding->update);
  EXPECT_DOUBLE_EQ(0.5, std::get<double>(expressionValue(binding->initial)));
}

// initial может быть распределением.
TEST_F(PlanTest, AcceptsDistributionAsInitial)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["q"] = param(abm::config::Value{std::string{"normal(0.5, 0.0)"}},
                                   abm::config::Value{std::string{"q + 0.1"}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors()) << (result.messages.empty() ? std::string{} : result.messages.front().text);
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "q");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->initial);
  EXPECT_TRUE(binding->initial->usesDistributions());
}

// ошибки initial: поле агента, step и агрегат.
TEST_F(PlanTest, RejectsBadInitial)
{
  abm::config::SimulationConfig fieldConfig = configFor("bass");
  fieldConfig.model.params["q"] = param(abm::config::Value{std::string{"p + 1"}},
                                        abm::config::Value{std::string{"q + 0.1"}});

  const abm::plan::PlanResult fieldResult = build(fieldConfig);

  EXPECT_FALSE(fieldResult.plan.has_value());
  EXPECT_TRUE(hasError(fieldResult, "параметр \"q\""));

  abm::config::SimulationConfig stepConfig = configFor("bass");
  stepConfig.model.params["q"] = param(abm::config::Value{std::string{"step"}},
                                       abm::config::Value{std::string{"q + 0.1"}});

  const abm::plan::PlanResult stepResult = build(stepConfig);

  EXPECT_FALSE(stepResult.plan.has_value());
  EXPECT_TRUE(hasError(stepResult, "параметр \"q\""));

  abm::config::SimulationConfig aggregateConfig = configFor("bass");
  aggregateConfig.model.params["q"] = param(abm::config::Value{std::string{"mean(adopted)"}},
                                            abm::config::Value{std::string{"q + 0.1"}});

  const abm::plan::PlanResult aggregateResult = build(aggregateConfig);

  EXPECT_FALSE(aggregateResult.plan.has_value());
  EXPECT_TRUE(hasError(aggregateResult, "параметр \"q\""));
}

// функция без распределений в initial сворачивается в литерал.
TEST_F(PlanTest, FoldsInitialCallsWithoutDistributions)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = std::string{"abs(-0.3)"};

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->initial);
  EXPECT_FALSE(binding->initial->usesFields());
  EXPECT_FALSE(binding->initial->usesStep());
  EXPECT_FALSE(binding->initial->usesAggregates());
  EXPECT_FALSE(binding->initial->usesDistributions());
  EXPECT_DOUBLE_EQ(0.3, std::get<double>(bindingValue(*binding)));
}

// распределение в initial остаётся выражением и выполняется при сборке.
TEST_F(PlanTest, KeepsInitialDistributionAsExpression)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = std::string{"normal(0.5, 0.0)"};

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->initial);
  EXPECT_TRUE(binding->initial->usesDistributions());
}

// агрегат в initial отвергается отдельным сообщением.
TEST_F(PlanTest, RejectsAggregateInInitial)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = param(abm::config::Value{std::string{"mean(adopted)"}});

  const abm::plan::PlanResult result = build(config);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"p\""));

  bool mentionsAggregate = false;

  for(const abm::common::Message& message : result.messages)
  {
    if(message.text.find("агрегаты") != std::string::npos)
      mentionsAggregate = true;
  }

  EXPECT_TRUE(mentionsAggregate) << (result.messages.empty() ? std::string{} : result.messages.front().text);
}

// имя, объявленное и функцией, и распределением, — ошибка плана.
TEST_F(PlanTest, RejectsAmbiguousCallName)
{
  abm::core::DescriptorRegistry registry;
  registry.registerModelDescriptor("bass", bassDescriptor());
  abm::core::registerBuiltinAggregations(registry);
  abm::expr::registerBuiltinExpressions(registry);
  registry.registerFunctionDescriptor("dup", abm::core::FunctionDescriptor{1, &identityFunction});
  registry.registerDistributionDescriptor("dup", abm::core::DistributionDescriptor{1, &constantSample});

  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] = param(std::nullopt, abm::config::Value{std::string{"dup(1)"}});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, registry);

  EXPECT_FALSE(result.plan.has_value());
  EXPECT_TRUE(hasError(result, "параметр \"p\""));
}

// вызов с арностью больше стека вычисляется без переполнения.
TEST_F(PlanTest, EvaluatesCallWithManyArguments)
{
  abm::core::DescriptorRegistry registry;
  registry.registerModelDescriptor("bass", bassDescriptor());
  abm::core::registerBuiltinAggregations(registry);
  abm::expr::registerBuiltinExpressions(registry);
  registry.registerFunctionDescriptor("sum12", abm::core::FunctionDescriptor{12, &sumArguments});

  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] =
    param(std::nullopt, abm::config::Value{std::string{"sum12(1,2,3,4,5,6,7,8,9,10,11,12)"}});

  abm::plan::Planner planner;
  const abm::plan::PlanResult result = planner.build(config, registry);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->update);
  EXPECT_DOUBLE_EQ(78.0, std::get<double>(expressionValue(binding->update)));
}

// распределение допустимо в правиле обновления.
TEST_F(PlanTest, AcceptsUpdateDistribution)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["q"] =
    param(std::nullopt, abm::config::Value{std::string{"normal(0.5, 0.0)"}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "q");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->update);
  EXPECT_TRUE(binding->update->usesDistributions());
}

// функция в правиле обновления не считается агрегатом и вычисляется.
TEST_F(PlanTest, EvaluatesFunctionCallInUpdate)
{
  abm::config::SimulationConfig config = configFor("bass");
  config.model.params["p"] =
    param(abm::config::Value{0.1}, abm::config::Value{std::string{"min(0.2, p + 0.1)"}});

  const abm::plan::PlanResult result = build(config);

  ASSERT_FALSE(result.hasErrors());
  ASSERT_TRUE(result.plan.has_value());

  const abm::plan::Binding* binding = bindingFor(*result.plan, "p");
  ASSERT_NE(nullptr, binding);
  ASSERT_NE(nullptr, binding->update);
  EXPECT_FALSE(binding->update->usesAggregates());
  EXPECT_DOUBLE_EQ(0.1, std::get<double>(expressionValue(binding->update)));
}
