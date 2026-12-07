#pragma once

#include <memory>
#include <string>
#include <vector>

#include "expr/Expression.h"

namespace abm::expr
{

/// Узел AST выражения.
struct Expression::Node
{
  enum class Type
  {
    Literal, ///< Литеральное значение.
    Field,   ///< Чтение поля.
    Step,    ///< Номер шага.
    Unary,   ///< Унарная операция.
    Binary,  ///< Бинарная операция.
    Call     ///< Вызов функции.
  }; // enum class Type

  Type type{Type::Literal};                            ///< Вид узла.
  core::Value literal{};                               ///< Значение литерала.
  core::FieldReference field{};                        ///< Поле для чтения.
  char op{};                                           ///< Оператор.
  std::string name;                                    ///< Имя функции.
  std::vector<std::shared_ptr<const Node>> args;       ///< Дочерние узлы.
}; // struct Expression::Node

} // namespace abm::expr
