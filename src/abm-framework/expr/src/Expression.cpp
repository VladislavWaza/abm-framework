#include "expr/Expression.h"

#include <cassert>
#include <utility>

#include "expr/ExpressionNode.h"

namespace abm::expr
{

namespace
{

/// Получить вещественное значение.
/// @param value Значение выражения.
/// @return Число как double.
double asDouble(const core::Value& value)
{
  if(const auto* real = std::get_if<double>(&value))
    return *real;

  if(const auto* integer = std::get_if<std::int64_t>(&value))
    return static_cast<double>(*integer);

  return std::get<bool>(value) ? 1.0 : 0.0;
}

/// Получить целое значение.
/// @param value Значение выражения.
/// @return Число как int64.
std::int64_t asInteger(const core::Value& value)
{
  if(const auto* integer = std::get_if<std::int64_t>(&value))
    return *integer;

  if(const auto* real = std::get_if<double>(&value))
    return static_cast<std::int64_t>(*real);

  return std::get<bool>(value) ? 1 : 0;
}

/// Есть ли среди значений вещественное.
/// @param left Левое значение.
/// @param right Правое значение.
/// @return true, если результат должен быть double.
bool hasReal(const core::Value& left, const core::Value& right)
{
  return std::holds_alternative<double>(left) || std::holds_alternative<double>(right);
}

/// Вычислить бинарную операцию.
/// @param op Оператор.
/// @param left Левое значение.
/// @param right Правое значение.
/// @return Результат.
core::Value binary(const char op, const core::Value& left, const core::Value& right)
{
  if(op == '/' || hasReal(left, right))
  {
    const double l = asDouble(left);
    const double r = asDouble(right);

    switch(op)
    {
      case '+':
        return l + r;
      case '-':
        return l - r;
      case '*':
        return l * r;
      case '/':
        return r == 0.0 ? 0.0 : l / r;
      default:
        assert(false);
        return 0.0;
    }
  }

  const std::int64_t l = asInteger(left);
  const std::int64_t r = asInteger(right);

  switch(op)
  {
    case '+':
      return l + r;
    case '-':
      return l - r;
    case '*':
      return l * r;
    default:
      assert(false);
      return std::int64_t{0};
  }
}

/// Вычислить узел.
/// @param node Узел AST.
/// @param context Контекст.
/// @return Значение узла.
core::Value evaluateNode(const Expression::Node& node, const EvalContext& context)
{
  switch(node.kind)
  {
    case Expression::Node::Kind::Literal:
      return node.literal;

    case Expression::Node::Kind::Field:
      return context.field(node.field);

    case Expression::Node::Kind::Step:
      return context.step();

    case Expression::Node::Kind::Unary:
    {
      const core::Value value = evaluateNode(*node.args.front(), context);

      if(node.op == '+')
        return value;

      if(const auto* real = std::get_if<double>(&value))
        return -*real;

      return -asInteger(value);
    }

    case Expression::Node::Kind::Binary:
      return binary(node.op, evaluateNode(*node.args[0], context), evaluateNode(*node.args[1], context));

    case Expression::Node::Kind::Call:
      assert(false);
      return 0.0;
  }

  assert(false);
  return 0.0;
}

/// Проверить, использует ли узел поля.
/// @param node Узел AST.
/// @return true, если есть обращение к полю.
bool usesFields(const Expression::Node& node)
{
  if(node.kind == Expression::Node::Kind::Field)
    return true;

  for(const auto& arg : node.args)
  {
    if(usesFields(*arg))
      return true;
  }

  return false;
}

/// Проверить, использует ли узел step.
/// @param node Узел AST.
/// @return true, если есть обращение к step.
bool usesStep(const Expression::Node& node)
{
  if(node.kind == Expression::Node::Kind::Step)
    return true;

  for(const auto& arg : node.args)
  {
    if(usesStep(*arg))
      return true;
  }

  return false;
}

/// Проверить, содержит ли узел вызов.
/// @param node Узел AST.
/// @return true, если есть вызов.
bool usesCalls(const Expression::Node& node)
{
  if(node.kind == Expression::Node::Kind::Call)
    return true;

  for(const auto& arg : node.args)
  {
    if(usesCalls(*arg))
      return true;
  }

  return false;
}

} // namespace

Expression::Expression(std::shared_ptr<const Node> root, const bool usesFieldsFlag, const bool usesStepFlag,
                       const bool usesCallsFlag)
  : m_root{std::move(root)}
  , m_usesFields{usesFieldsFlag}
  , m_usesStep{usesStepFlag}
  , m_usesCalls{usesCallsFlag}
{
}

std::shared_ptr<const Expression> Expression::literal(core::Value value)
{
  auto node = std::make_shared<Node>();
  node->kind = Node::Kind::Literal;
  node->literal = std::move(value);

  return std::shared_ptr<const Expression>{new Expression{std::move(node), false, false, false}};
}

core::Value Expression::evaluate(const EvalContext& context) const
{
  assert(m_root != nullptr);
  return evaluateNode(*m_root, context);
}

bool Expression::usesFields() const
{
  return m_usesFields;
}

bool Expression::usesStep() const
{
  return m_usesStep;
}

bool Expression::usesCalls() const
{
  return m_usesCalls;
}

} // namespace abm::expr
