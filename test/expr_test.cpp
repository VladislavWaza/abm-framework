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
}; // class FakeContext

/// Разобрать выражение без полей.
abm::expr::ParseResult parseWithoutFields(const std::string_view text)
{
  return abm::expr::ExpressionParser::parse(text, [](std::string_view) { return std::nullopt; });
}

} // namespace

/// @brief Приоритет операций и целая арифметика.
TEST(Expr, EvaluatesArithmeticWithPrecedence)
{
  const abm::expr::ParseResult parsed = parseWithoutFields("1 + 2 * 3");

  ASSERT_TRUE(parsed.expression);
  EXPECT_EQ(std::int64_t{7}, std::get<std::int64_t>(parsed.expression->evaluate(FakeContext{})));
}

/// @brief Выражение читает поле из контекста.
TEST(Expr, ReadsFields)
{
  const entt::id_type fieldId = entt::hashed_string::value("q");

  const abm::expr::ParseResult parsed = abm::expr::ExpressionParser::parse(
    "q + 0.01", [&](const std::string_view name)
    {
      return name == "q" ? std::optional<abm::core::FieldReference>{
                             abm::core::FieldReference{.component = 1, .field = fieldId}}
                         : std::nullopt;
    });

  ASSERT_TRUE(parsed.expression);

  FakeContext context;
  context.fields[fieldId] = 0.5;

  EXPECT_DOUBLE_EQ(0.51, std::get<double>(parsed.expression->evaluate(context)));
}

/// @brief step доступен как значение выражения.
TEST(Expr, ReadsStep)
{
  const abm::expr::ParseResult parsed = parseWithoutFields("step * 2");

  ASSERT_TRUE(parsed.expression);

  FakeContext context;
  context.stepValue = 4;

  EXPECT_EQ(std::int64_t{8}, std::get<std::int64_t>(parsed.expression->evaluate(context)));
}

/// @brief Синтаксическая ошибка возвращается текстом.
TEST(Expr, ReportsSyntaxError)
{
  const abm::expr::ParseResult parsed = parseWithoutFields("1 +");

  EXPECT_FALSE(parsed.expression);
  EXPECT_FALSE(parsed.error.empty());
}

/// @brief Вызовы распознаются, но на этом этапе не вычисляются.
TEST(Expr, MarksCalls)
{
  const abm::expr::ParseResult parsed = parseWithoutFields("mean(1)");

  ASSERT_TRUE(parsed.expression);
  EXPECT_TRUE(parsed.expression->usesCalls());
}
