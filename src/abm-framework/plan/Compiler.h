#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <entt/entt.hpp>

#include "common/Log.h"
#include "config/ConfigTypes.h"
#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "expr/Expression.h"
#include "expr/ExpressionNode.h"
#include "expr/ExpressionParser.h"
#include "plan/SimulationPlan.h"

namespace abm::plan
{

/// Что разрешено выражению при компиляции.
struct Policy
{
  bool fields;        ///< Чтение полей агента.
  bool step;          ///< Номер шага.
  bool aggregates;    ///< Агрегаты по полю.
  bool distributions; ///< Распределения.
  const char* subject; ///< Как назвать выражение в сообщении об ошибке.
}; // struct Policy

/// Начальное значение: только данные, распределения допустимы.
inline constexpr Policy INITIAL_POLICY{false, false, false, true, "начальное значение"};

/// Правило обновления: допустимо всё.
inline constexpr Policy UPDATE_POLICY{true, true, true, true, "выражение обновления"};

/// Метрика: агрегаты и шаг, без полей агента и случайности.
inline constexpr Policy METRIC_POLICY{false, true, true, false, "метрика"};

/// Превращает значения конфига в проверенные выражения и биндинги.
class Compiler
{
public:
  /// Создать компилятор над компонентами модели и реестром механизмов.
  /// @param components Компоненты модели — область видимости полей.
  /// @param descriptors Реестр функций, распределений и агрегаций.
  /// @param messages Приёмник сообщений планирования.
  Compiler(const std::vector<abm::core::ComponentDescriptor>& components,
           const abm::core::DescriptorRegistry& descriptors, std::vector<abm::common::Message>& messages);

  /// Скомпилировать параметр модели.
  /// @param key Имя параметра — имя поля компонента.
  /// @param value Значение из конфига: скаляр или `{initial?, update?}`.
  /// @return Биндинг или nullopt при ошибке (сообщение добавлено).
  std::optional<Binding> compileParam(std::string_view key, const abm::config::Value& value);

  /// Скомпилировать метрику.
  /// @param metric Описание метрики из конфига.
  /// @return Биндинг метрики или nullopt при ошибке (сообщение добавлено).
  std::optional<MetricBinding> compileMetric(const abm::config::Metric& metric);

private:
  /// Разобранная форма параметра.
  struct ParamSpec
  {
    std::optional<abm::config::Value> initial; ///< Начальное значение.
    std::optional<abm::config::Value> update;  ///< Правило обновления.
  }; // struct ParamSpec

  /// Разобрать скаляр или `{initial?, update?}`.
  std::optional<ParamSpec> splitParamSpec(const abm::config::Value& source, std::string_view label);

  /// Скомпилировать значение конфига в выражение по политике.
  std::optional<std::shared_ptr<const abm::expr::Expression>>
  compileValue(const abm::config::Value& source, const entt::meta_type& fieldType, std::string_view label,
               const Policy& policy);

  /// Разобрать текст выражения с разрешением полей и вызовов.
  std::shared_ptr<const abm::expr::Expression> compileText(std::string_view text, std::string_view label);

  /// Проверить выражение политикой; при нарушении добавить сообщение.
  bool satisfies(const abm::expr::Expression& expression, const Policy& policy, std::string_view label);

  /// Вычислить выражение без зависимостей от прогона и заменить литералом.
  std::optional<std::shared_ptr<const abm::expr::Expression>>
  fold(const abm::expr::Expression& expression, const entt::meta_type& fieldType, std::string_view label);

  /// Найти все поля с именем среди компонентов модели.
  std::vector<abm::core::FieldReference> findFields(std::string_view name) const;

  /// Найти единственное читаемое поле по имени (для выражений).
  std::optional<abm::core::FieldReference> resolveField(std::string_view name) const;

  /// Найти поле, в которое можно писать параметром.
  std::optional<abm::core::FieldReference> resolveWritableField(std::string_view key, std::string_view label);

  /// Разрешить вызов по имени и аргументам.
  abm::expr::CallResolution
  resolveCall(std::string_view name,
              const std::vector<std::shared_ptr<const abm::expr::Expression::Node>>& args) const;

  /// Привести значение к типу поля.
  bool convertToField(const abm::core::Value& source, std::string_view label, const entt::meta_type& fieldType,
                      abm::core::Value& out);

  void error(std::string_view label, std::string_view text);
  void warning(std::string_view label, std::string_view text);

  const std::vector<abm::core::ComponentDescriptor>& m_components; ///< Компоненты модели.
  const abm::core::DescriptorRegistry& m_descriptors;              ///< Реестр механизмов.
  std::vector<abm::common::Message>& m_messages;                   ///< Сообщения планирования.
}; // class Compiler

} // namespace abm::plan
