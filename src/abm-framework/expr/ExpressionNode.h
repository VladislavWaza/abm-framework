#pragma once

#include <memory>
#include <variant>
#include <vector>

#include <entt/entt.hpp>

#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "expr/Expression.h"

namespace abm::expr
{

/// Разрешённая агрегация по полю.
struct AggregateCall
{
  core::AggregationDescriptor descriptor{}; ///< Как считать агрегат.
  core::FieldReference field{};             ///< Поле, по которому считается.
  entt::meta_type fieldType{};              ///< Тип поля для накопителя.
}; // struct AggregateCall

/// Разрешённый вызов: чем именно оказалось имя.
using CallPayload =
  std::variant<std::monostate, core::FunctionDescriptor, core::DistributionDescriptor, AggregateCall>;

/// Узел AST выражения.
struct Expression::Node
{
  enum class Type
  {
    Literal,      ///< Литеральное значение.
    Field,        ///< Чтение поля агента.
    Step,         ///< Номер шага.
    Unary,        ///< Унарная операция.
    Binary,       ///< Бинарная операция.
    Function,     ///< Вычислительная функция.
    Distribution, ///< Распределение.
    Aggregate     ///< Агрегация по полю всех агентов.
  }; // enum class Type

  Type type{Type::Literal};                      ///< Вид узла.
  core::Value literal{};                         ///< Значение литерала.
  core::FieldReference field{};                  ///< Поле для чтения.
  char op{};                                     ///< Оператор.
  std::vector<std::shared_ptr<const Node>> args; ///< Дочерние узлы.
  CallPayload call{};                            ///< Разрешённый вызов.
}; // struct Expression::Node

} // namespace abm::expr
