#pragma once

#include <memory>
#include <string>
#include <variant>
#include <vector>

#include <entt/entt.hpp>

#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "expr/Expression.h"

namespace abm::expr
{

/// Узел AST выражения.
struct Expression::Node
{
  enum class Type
  {
    Literal,      ///< Литеральное значение.
    Field,        ///< Чтение поля.
    Step,         ///< Номер шага.
    Unary,        ///< Унарная операция.
    Binary,       ///< Бинарная операция.
    Call,         ///< Вызов до разрешения: есть только в дереве парсера.
    Function,     ///< Вычислительная функция.
    Distribution, ///< Распределение.
    Aggregate     ///< Агрегация по полю всех агентов.
  }; // enum class Type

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

  Type type{Type::Literal};                      ///< Вид узла.
  core::Value literal{};                         ///< Значение литерала.
  core::FieldReference field{};                  ///< Поле для чтения.
  char op{};                                     ///< Оператор.
  std::string name;                              ///< Имя вызова: заполнено только у Type::Call.
  std::vector<std::shared_ptr<const Node>> args; ///< Дочерние узлы.
  CallPayload call{};                            ///< Разрешённый вызов.
}; // struct Expression::Node

} // namespace abm::expr
