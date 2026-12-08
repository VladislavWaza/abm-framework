#include "expr/ExpressionParser.h"

#include <cassert>
#include <charconv>
#include <cctype>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "core/Value.h"
#include "expr/ExpressionNode.h"

namespace abm::expr
{

namespace
{

using Node = Expression::Node;
using NodePtr = std::shared_ptr<const Node>;

/// Разобрать число в типе T как литерал выражения.
/// @param token Текст числа.
/// @return Значение или nullopt, если текст не является числом этого типа.
template<typename T>
std::optional<core::Value> readLiteral(const std::string& token)
{
  T value{};

  if(std::from_chars(token.data(), token.data() + token.size(), value).ec != std::errc{})
    return std::nullopt;

  return core::Value{value};
}

/// Вид узла по разрешённому вызову.
/// @param payload Разрешённый вызов.
/// @return Вид узла AST.
Node::Type typeOfCall(const CallPayload& payload)
{
  if(std::holds_alternative<AggregateCall>(payload))
    return Node::Type::Aggregate;

  if(std::holds_alternative<core::DistributionDescriptor>(payload))
    return Node::Type::Distribution;

  assert(std::holds_alternative<core::FunctionDescriptor>(payload));
  return Node::Type::Function;
}

/// Разобрать строку в AST.
class Parser
{
public:
  Parser(const std::string_view text, const FieldResolver& resolveField, const CallResolver& resolveCall)
    : m_text{text}
    , m_resolveField{resolveField}
    , m_resolveCall{resolveCall}
  {
  }

  /// Разобрать выражение целиком.
  /// @return Корень AST или nullptr при ошибке.
  NodePtr parse()
  {
    NodePtr root = parseExpression();

    skipSpaces();

    if(root && m_pos != m_text.size())
      fail("неожиданный символ");

    return m_error.empty() ? root : nullptr;
  }

  /// Текст ошибки.
  const std::string& error() const
  {
    return m_error;
  }

private:
  NodePtr parseExpression()
  {
    return parseChain(&Parser::parseTerm, "+-");
  }

  NodePtr parseTerm()
  {
    return parseChain(&Parser::parseUnary, "*/");
  }

  /// Разобрать левоассоциативную цепочку операторов.
  /// @param next Разбор одного операнда.
  /// @param ops Допустимые операторы.
  /// @return Дерево цепочки или nullptr при ошибке.
  NodePtr parseChain(NodePtr (Parser::*next)(), const std::string_view ops)
  {
    NodePtr left = (this->*next)();

    while(left)
    {
      skipSpaces();

      if(m_pos >= m_text.size() || ops.find(m_text[m_pos]) == std::string_view::npos)
        break;

      const char op = m_text[m_pos++];
      left = binary(op, std::move(left), (this->*next)());
    }

    return left;
  }

  NodePtr parseUnary()
  {
    skipSpaces();

    if(match('+') || match('-'))
    {
      const char op = m_text[m_pos - 1];
      NodePtr operand = parseUnary();

      if(!operand)
        return nullptr;

      auto node = makeNode(Node::Type::Unary);
      node->op = op;
      node->args.push_back(std::move(operand));
      return node;
    }

    return parsePrimary();
  }

  NodePtr parsePrimary()
  {
    skipSpaces();

    if(m_pos >= m_text.size())
    {
      fail("неожиданный конец выражения");
      return nullptr;
    }

    if(match('('))
    {
      NodePtr node = parseExpression();

      if(!node)
        return nullptr;

      if(!match(')'))
      {
        fail("ожидается )");
        return nullptr;
      }

      return node;
    }

    if(std::isdigit(static_cast<unsigned char>(m_text[m_pos])) != 0)
      return parseNumber();

    if(isIdentifierStart(m_text[m_pos]))
      return parseIdentifier();

    fail("ожидается значение");
    return nullptr;
  }

  NodePtr parseNumber()
  {
    const std::size_t start = m_pos;
    bool real = false;

    while(m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos])) != 0)
      ++m_pos;

    if(m_pos < m_text.size() && m_text[m_pos] == '.')
    {
      real = true;
      ++m_pos;

      while(m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos])) != 0)
        ++m_pos;
    }

    if(m_pos < m_text.size() && (m_text[m_pos] == 'e' || m_text[m_pos] == 'E'))
    {
      real = true;
      ++m_pos;

      if(m_pos < m_text.size() && (m_text[m_pos] == '+' || m_text[m_pos] == '-'))
        ++m_pos;

      while(m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos])) != 0)
        ++m_pos;
    }

    const std::string token{m_text.substr(start, m_pos - start)};
    const std::optional<core::Value> literal =
      real ? readLiteral<double>(token) : readLiteral<std::int64_t>(token);

    if(!literal)
    {
      fail("не удалось разобрать число");
      return nullptr;
    }

    auto node = makeNode(Node::Type::Literal);
    node->literal = *literal;
    return node;
  }

  NodePtr parseIdentifier()
  {
    const std::size_t start = m_pos;

    while(m_pos < m_text.size() && isIdentifierPart(m_text[m_pos]))
      ++m_pos;

    const std::string name{m_text.substr(start, m_pos - start)};

    if(name == "true" || name == "false")
    {
      auto node = makeNode(Node::Type::Literal);
      node->literal = name == "true";
      return node;
    }

    if(name == "step")
      return makeNode(Node::Type::Step);

    skipSpaces();

    if(match('('))
      return parseCall(name);

    const std::optional<core::FieldReference> field = m_resolveField(name);

    if(!field)
    {
      fail("поле \"" + name + "\" не найдено");
      return nullptr;
    }

    auto node = makeNode(Node::Type::Field);
    node->field = *field;
    return node;
  }

  NodePtr parseCall(const std::string& name)
  {
    std::vector<NodePtr> args;

    skipSpaces();

    if(!match(')'))
    {
      while(true)
      {
        NodePtr arg = parseExpression();

        if(!arg)
          return nullptr;

        args.push_back(std::move(arg));
        skipSpaces();

        if(match(')'))
          break;

        if(!match(','))
        {
          fail("ожидается , или )");
          return nullptr;
        }
      }
    }

    const CallResolution resolution = m_resolveCall(name, args);

    if(!resolution.payload)
    {
      fail(resolution.error.empty() ? "не удалось разрешить вызов \"" + name + "\"" : resolution.error);
      return nullptr;
    }

    auto node = makeNode(typeOfCall(*resolution.payload));

    if(node->type != Node::Type::Aggregate)
      node->args = std::move(args);

    node->call = *resolution.payload;
    return node;
  }

  NodePtr binary(const char op, NodePtr left, NodePtr right)
  {
    if(!left || !right)
      return nullptr;

    auto node = makeNode(Node::Type::Binary);
    node->op = op;
    node->args.push_back(std::move(left));
    node->args.push_back(std::move(right));
    return node;
  }

  /// Создать узел заданного вида.
  /// @param type Вид узла.
  /// @return Новый узел для заполнения.
  static std::shared_ptr<Node> makeNode(const Node::Type type)
  {
    auto node = std::make_shared<Node>();
    node->type = type;
    return node;
  }

  bool match(const char expected)
  {
    skipSpaces();

    if(m_pos < m_text.size() && m_text[m_pos] == expected)
    {
      ++m_pos;
      return true;
    }

    return false;
  }

  void skipSpaces()
  {
    while(m_pos < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_pos])) != 0)
      ++m_pos;
  }

  static bool isIdentifierStart(const char value)
  {
    return std::isalpha(static_cast<unsigned char>(value)) != 0 || value == '_';
  }

  static bool isIdentifierPart(const char value)
  {
    return std::isalnum(static_cast<unsigned char>(value)) != 0 || value == '_';
  }

  void fail(std::string message)
  {
    if(m_error.empty())
      m_error = std::move(message);
  }

  std::string_view m_text;
  const FieldResolver& m_resolveField;
  const CallResolver& m_resolveCall;
  std::size_t m_pos{};
  std::string m_error;
}; // class Parser

} // namespace

ParseResult ExpressionParser::parse(const std::string_view text, const FieldResolver& resolveField,
                                    const CallResolver& resolveCall)
{
  Parser parser{text, resolveField, resolveCall};
  NodePtr root = parser.parse();

  if(!root)
    return ParseResult{nullptr, parser.error()};

  return ParseResult{
    std::shared_ptr<const Expression>{new Expression{std::move(root)}},
    {},
  };
}

} // namespace abm::expr
