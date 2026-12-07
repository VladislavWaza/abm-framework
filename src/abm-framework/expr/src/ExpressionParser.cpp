#include "expr/ExpressionParser.h"

#include <charconv>
#include <cctype>
#include <string>
#include <utility>

#include "expr/ExpressionNode.h"

namespace abm::expr
{

namespace
{

using Node = Expression::Node;
using NodePtr = std::shared_ptr<const Node>;

/// Разобрать строку в AST.
class Parser
{
public:
  Parser(const std::string_view text, const FieldResolver& resolve)
    : m_text{text}
    , m_resolve{resolve}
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
    NodePtr left = parseTerm();

    while(left)
    {
      if(match('+'))
        left = binary('+', std::move(left), parseTerm());
      else if(match('-'))
        left = binary('-', std::move(left), parseTerm());
      else
        break;
    }

    return left;
  }

  NodePtr parseTerm()
  {
    NodePtr left = parseUnary();

    while(left)
    {
      if(match('*'))
        left = binary('*', std::move(left), parseUnary());
      else if(match('/'))
        left = binary('/', std::move(left), parseUnary());
      else
        break;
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

      auto node = std::make_shared<Node>();
      node->kind = Node::Kind::Unary;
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
    auto node = std::make_shared<Node>();
    node->kind = Node::Kind::Literal;

    if(real)
    {
      double value{};

      if(std::from_chars(token.data(), token.data() + token.size(), value).ec != std::errc{})
      {
        fail("не удалось разобрать число");
        return nullptr;
      }

      node->literal = value;
    }
    else
    {
      std::int64_t value{};

      if(std::from_chars(token.data(), token.data() + token.size(), value).ec != std::errc{})
      {
        fail("не удалось разобрать число");
        return nullptr;
      }

      node->literal = value;
    }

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
      auto node = std::make_shared<Node>();
      node->kind = Node::Kind::Literal;
      node->literal = name == "true";
      return node;
    }

    if(name == "step")
    {
      auto node = std::make_shared<Node>();
      node->kind = Node::Kind::Step;
      return node;
    }

    skipSpaces();

    if(match('('))
      return parseCall(name);

    const std::optional<core::FieldReference> field = m_resolve(name);

    if(!field)
    {
      fail("поле \"" + name + "\" не найдено");
      return nullptr;
    }

    auto node = std::make_shared<Node>();
    node->kind = Node::Kind::Field;
    node->field = *field;
    return node;
  }

  NodePtr parseCall(const std::string& name)
  {
    auto node = std::make_shared<Node>();
    node->kind = Node::Kind::Call;
    node->name = name;

    skipSpaces();

    if(!match(')'))
    {
      while(true)
      {
        NodePtr arg = parseExpression();

        if(!arg)
          return nullptr;

        node->args.push_back(std::move(arg));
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

    return node;
  }

  NodePtr binary(const char op, NodePtr left, NodePtr right)
  {
    if(!left || !right)
      return nullptr;

    auto node = std::make_shared<Node>();
    node->kind = Node::Kind::Binary;
    node->op = op;
    node->args.push_back(std::move(left));
    node->args.push_back(std::move(right));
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
  const FieldResolver& m_resolve;
  std::size_t m_pos{};
  std::string m_error;
}; // class Parser

/// Проверить, использует ли AST поля.
bool usesFields(const Node& node)
{
  if(node.kind == Node::Kind::Field)
    return true;

  for(const auto& arg : node.args)
  {
    if(usesFields(*arg))
      return true;
  }

  return false;
}

/// Проверить, использует ли AST step.
bool usesStep(const Node& node)
{
  if(node.kind == Node::Kind::Step)
    return true;

  for(const auto& arg : node.args)
  {
    if(usesStep(*arg))
      return true;
  }

  return false;
}

/// Проверить, содержит ли AST вызов.
bool usesCalls(const Node& node)
{
  if(node.kind == Node::Kind::Call)
    return true;

  for(const auto& arg : node.args)
  {
    if(usesCalls(*arg))
      return true;
  }

  return false;
}

} // namespace

ParseResult ExpressionParser::parse(const std::string_view text, const FieldResolver& resolve)
{
  Parser parser{text, resolve};
  NodePtr root = parser.parse();

  if(!root)
    return ParseResult{nullptr, parser.error()};

  const bool fields = usesFields(*root);
  const bool step = usesStep(*root);
  const bool calls = usesCalls(*root);

  return ParseResult{
    std::shared_ptr<const Expression>{new Expression{std::move(root), fields, step, calls}},
    {},
  };
}

} // namespace abm::expr
