#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>

#include <gtest/gtest.h>

#include "core/Reflection.h"
#include "expr/EvalContext.h"
#include "expr/ExpressionParser.h"

namespace
{

/// Контекст с подставными значениями полей.
class FakeContext final : public abm::expr::EvalContext
{
public:
  std::map<entt::id_type, abm::core::Value> fields; ///< Значения полей.
  std::int64_t stepValue{};                        ///< Номер шага.

  abm::core::Value field(const abm::core::FieldReference& field) const override
  {
    const auto found = fields.find(field.field);
    return found == fields.end() ? abm::core::Value{0.0} : found->second;
  }

  std::int64_t step() const override
  {
    return stepValue;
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
}; // class FakeContext

/// Разобрать выражение без полей и без разрешённых вызовов.
abm::expr::ParseResult parseWithoutFields(const std::string_view text)
{
  return abm::expr::ExpressionParser::parse(
    text, [](std::string_view) { return std::nullopt; },
    [](std::string_view, const auto&)
    { return abm::expr::CallResolution{std::nullopt, "вызовы не поддерживаются"}; });
}

} // namespace

// приоритет операций и целая арифметика.
TEST(Expr, EvaluatesArithmeticWithPrecedence)
{
  const abm::expr::ParseResult parsed = parseWithoutFields("1 + 2 * 3");

  ASSERT_TRUE(parsed.expression);

  FakeContext context;

  EXPECT_EQ(std::int64_t{7}, std::get<std::int64_t>(parsed.expression->evaluate(context)));
}

// скобки, унарный минус, деление на ноль, экспонента и логические литералы.
TEST(Expr, EvaluatesParenthesesUnaryAndLiterals)
{
  struct Case
  {
    const char* text;
    abm::core::Value expected;
  }; // struct Case

  const Case cases[] = {
    {"(1 + 2) * 3", std::int64_t{9}},
    {"-(1 + 2)", std::int64_t{-3}},
    {"-2 * 3", std::int64_t{-6}},
    {"1 / 0", 0.0},
    {"1e3", 1000.0},
    {"2.5 - 1", 1.5},
    {"true", true},
    {"false", false},
  };

  for(const Case& item : cases)
  {
    const abm::expr::ParseResult parsed = parseWithoutFields(item.text);
    FakeContext context;

    ASSERT_TRUE(parsed.expression) << item.text;
    EXPECT_EQ(item.expected, parsed.expression->evaluate(context)) << item.text;
  }
}

// выражение читает поле и step из контекста.
TEST(Expr, ReadsFieldAndStep)
{
  const entt::id_type fieldId = entt::hashed_string::value("q");

  const abm::expr::ParseResult fieldParsed = abm::expr::ExpressionParser::parse(
    "q + 0.01", [&](const std::string_view name)
    {
      return name == "q" ? std::optional<abm::core::FieldReference>{
                             abm::core::FieldReference{.component = 1, .field = fieldId}}
                         : std::nullopt;
    },
    [](std::string_view, const auto&) { return abm::expr::CallResolution{std::nullopt, "вызовы не поддерживаются"}; });

  ASSERT_TRUE(fieldParsed.expression);

  FakeContext fieldContext;
  fieldContext.fields[fieldId] = 0.5;

  EXPECT_DOUBLE_EQ(0.51, std::get<double>(fieldParsed.expression->evaluate(fieldContext)));

  const abm::expr::ParseResult stepParsed = parseWithoutFields("step * 2");

  ASSERT_TRUE(stepParsed.expression);

  FakeContext stepContext;
  stepContext.stepValue = 4;

  EXPECT_EQ(std::int64_t{8}, std::get<std::int64_t>(stepParsed.expression->evaluate(stepContext)));
}

// синтаксические ошибки сообщаются текстом, а не пустым результатом.
TEST(Expr, ReportsSyntaxErrors)
{
  for(const char* text : {"1 +", "(1", "1 + * 2", "", "nope", "1 2"})
  {
    const abm::expr::ParseResult parsed = parseWithoutFields(text);

    EXPECT_FALSE(parsed.expression) << text;
    EXPECT_FALSE(parsed.error.empty()) << text;
  }
}

// неразрешённый вызов сообщает ошибку резолвера, а не создаёт узел.
TEST(Expr, ReportsUnresolvedCall)
{
  const abm::expr::ParseResult parsed = parseWithoutFields("mean(1)");

  EXPECT_FALSE(parsed.expression);
  EXPECT_EQ("вызовы не поддерживаются", parsed.error);
}

// константность выражения определяется его зависимостями от прогона.
TEST(Expr, DetectsConstantExpressions)
{
  const entt::id_type fieldId = entt::hashed_string::value("q");

  const abm::expr::ParseResult constant = parseWithoutFields("1 + 2");

  ASSERT_TRUE(constant.expression);
  EXPECT_TRUE(constant.expression->isConstant());

  const abm::expr::ParseResult withStep = parseWithoutFields("step * 2");

  ASSERT_TRUE(withStep.expression);
  EXPECT_FALSE(withStep.expression->isConstant());

  const abm::expr::ParseResult withField = abm::expr::ExpressionParser::parse(
    "q + 1", [&](const std::string_view name)
    {
      return name == "q" ? std::optional<abm::core::FieldReference>{
                             abm::core::FieldReference{.component = 1, .field = fieldId}}
                         : std::nullopt;
    },
    [](std::string_view, const auto&)
    { return abm::expr::CallResolution{std::nullopt, "вызовы не поддерживаются"}; });

  ASSERT_TRUE(withField.expression);
  EXPECT_FALSE(withField.expression->isConstant());
}
