#include "expr/Expression.h"

#include <array>
#include <cassert>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "common/Random.h"
#include "core/Value.h"
#include "expr/ExpressionNode.h"

namespace abm::expr
{

namespace
{

/// Сколько аргументов вызова кладётся на стек без аллокации.
constexpr std::size_t SMALL_CALL_ARGS = 8;

/// Вычислить бинарную операцию в типе T.
/// @param op Оператор; деление приходит только для дробного типа.
/// @param left Левое значение.
/// @param right Правое значение.
/// @return Результат операции.
template<typename T>
T arithmetic(const char op, const T left, const T right)
{
  switch(op)
  {
    case '+':
      return left + right;
    case '-':
      return left - right;
    case '*':
      return left * right;
    default:
      assert(op == '/');
      return right == T{} ? T{} : left / right;
  }
}

/// Вычислить бинарную операцию над значениями.
/// @param op Оператор.
/// @param left Левое значение.
/// @param right Правое значение.
/// @return Результат; дробный при делении или дробном операнде.
core::Value binary(const char op, const core::Value& left, const core::Value& right)
{
  if(op == '/' || core::isReal(left) || core::isReal(right))
    return core::Value{arithmetic<double>(op, core::toReal(left), core::toReal(right))};

  return core::Value{arithmetic<std::int64_t>(op, core::toInteger(left), core::toInteger(right))};
}

/// Сменить знак значения.
/// @param value Значение выражения.
/// @return Значение с обратным знаком в том же типе.
core::Value negated(const core::Value& value)
{
  const auto negate = [](const auto item) -> core::Value
  {
    if constexpr(std::is_same_v<std::decay_t<decltype(item)>, bool>)
      return -static_cast<std::int64_t>(item);

    return -item;
  };

  return std::visit(negate, value);
}

/// Вычислить узел.
/// @param node Узел AST.
/// @param context Контекст.
/// @return Значение узла.
core::Value evaluateNode(const Expression::Node& node, EvalContext& context)
{
  switch(node.type)
  {
    case Expression::Node::Type::Literal:
      return node.literal;

    case Expression::Node::Type::Field:
      return context.field(node.field);

    case Expression::Node::Type::Step:
      return context.step();

    case Expression::Node::Type::Unary:
    {
      const core::Value value = evaluateNode(*node.args.front(), context);
      return node.op == '+' ? value : negated(value);
    }

    case Expression::Node::Type::Binary:
      return binary(node.op, evaluateNode(*node.args[0], context), evaluateNode(*node.args[1], context));

    case Expression::Node::Type::Function:
    case Expression::Node::Type::Distribution:
    {
      const std::size_t count = node.args.size();

      std::array<core::Value, SMALL_CALL_ARGS> small{};
      std::vector<core::Value> large;
      core::Value* slots = small.data();

      if(count > SMALL_CALL_ARGS)
      {
        large.resize(count);
        slots = large.data();
      }

      for(std::size_t index = 0; index < count; ++index)
        slots[index] = evaluateNode(*node.args[index], context);

      const core::FunctionArguments view{slots, count};

      if(node.type == Expression::Node::Type::Function)
        return std::get<core::FunctionDescriptor>(node.call).apply(view);

      abm::common::Random* random = context.rng();
      assert(random != nullptr);

      return std::get<core::DistributionDescriptor>(node.call).sample(view, *random);
    }

    case Expression::Node::Type::Aggregate:
    {
      const auto& aggregate = std::get<Expression::Node::AggregateCall>(node.call);
      return context.aggregate(aggregate.descriptor, aggregate.field, aggregate.fieldType);
    }

    case Expression::Node::Type::Call:
      assert(false);
      return 0.0;
  }

  assert(false);
  return 0.0;
}

/// Признаки того, что выражение использует поле, step или вызов.
enum NodeFlags : unsigned
{
  UsesField = 1u,
  UsesStep = 2u,
  UsesCall = 4u,
  UsesDistribution = 8u,
  UsesAggregate = 16u,
}; // enum NodeFlags

/// Собрать признаки использования по поддереву за один проход.
/// @param node Корень поддерева.
/// @return Битовая маска NodeFlags.
unsigned nodeFlags(const Expression::Node& node)
{
  unsigned flags = 0;

  switch(node.type)
  {
    case Expression::Node::Type::Field:
      flags |= UsesField;
      break;
    case Expression::Node::Type::Aggregate:
      flags |= UsesField | UsesCall | UsesAggregate;
      break;
    case Expression::Node::Type::Step:
      flags |= UsesStep;
      break;
    case Expression::Node::Type::Call:
    case Expression::Node::Type::Function:
      flags |= UsesCall;
      break;
    case Expression::Node::Type::Distribution:
      flags |= UsesCall | UsesDistribution;
      break;
    default:
      break;
  }

  for(const std::shared_ptr<const Expression::Node>& arg : node.args)
    flags |= nodeFlags(*arg);

  return flags;
}

/// Проверить, что узел скомпилирован и несёт payload своего вида.
/// @param node Корень поддерева.
void assertNodeIsCompiled(const Expression::Node& node)
{
  switch(node.type)
  {
    case Expression::Node::Type::Call:
      assert(false);
      break;
    case Expression::Node::Type::Function:
      assert(std::holds_alternative<core::FunctionDescriptor>(node.call));
      break;
    case Expression::Node::Type::Distribution:
      assert(std::holds_alternative<core::DistributionDescriptor>(node.call));
      break;
    case Expression::Node::Type::Aggregate:
      assert(std::holds_alternative<Expression::Node::AggregateCall>(node.call));
      break;
    default:
      break;
  }

  for(const std::shared_ptr<const Expression::Node>& arg : node.args)
    assertNodeIsCompiled(*arg);
}

/// Контекст, запрещающий всё, что зависит от прогона.
class ConstantContext final : public EvalContext
{
public:
  core::Value field(const core::FieldReference&) const override
  {
    assert(false);
    return core::Value{0.0};
  }

  std::int64_t step() const override
  {
    assert(false);
    return 0;
  }

  core::Value aggregate(const core::AggregationDescriptor&, const core::FieldReference&,
                        const entt::meta_type&) const override
  {
    assert(false);
    return 0.0;
  }

  abm::common::Random* rng() override
  {
    assert(false);
    return nullptr;
  }
}; // class ConstantContext

} // namespace

Expression::Expression(std::shared_ptr<const Node> root)
  : m_root{std::move(root)}
{
  if(!m_root)
    return;

  const unsigned flags = nodeFlags(*m_root);
  m_usesFields = (flags & UsesField) != 0u;
  m_usesStep = (flags & UsesStep) != 0u;
  m_usesCalls = (flags & UsesCall) != 0u;
  m_usesDistributions = (flags & UsesDistribution) != 0u;
  m_usesAggregates = (flags & UsesAggregate) != 0u;
}

std::shared_ptr<const Expression> Expression::literal(core::Value value)
{
  auto node = std::make_shared<Node>();
  node->type = Node::Type::Literal;
  node->literal = std::move(value);

  return fromNode(std::move(node));
}

std::shared_ptr<const Expression> Expression::fromNode(std::shared_ptr<const Node> root)
{
  if(root)
    assertNodeIsCompiled(*root);

  return std::shared_ptr<const Expression>{new Expression{std::move(root)}};
}

core::Value Expression::evaluate() const
{
  assert(m_root != nullptr);
  assert(!m_usesFields && !m_usesStep && !m_usesDistributions && !m_usesAggregates);

  ConstantContext context;
  return evaluateNode(*m_root, context);
}

core::Value Expression::evaluate(EvalContext& context) const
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

bool Expression::usesDistributions() const
{
  return m_usesDistributions;
}

bool Expression::usesAggregates() const
{
  return m_usesAggregates;
}

const Expression::Node& Expression::root() const
{
  assert(m_root != nullptr);
  return *m_root;
}

} // namespace abm::expr
