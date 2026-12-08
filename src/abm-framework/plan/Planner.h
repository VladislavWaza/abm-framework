#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include <entt/entt.hpp>

#include "common/Log.h"
#include "config/ConfigTypes.h"
#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "expr/ExpressionNode.h"
#include "plan/SimulationPlan.h"

namespace abm::plan
{

/// Собирает SimulationPlan из разобранного конфига и реестров.
class Planner
{
public:
  /// Собрать план симуляции.
  /// @param config Разобранный конфиг.
  /// @param descriptorsRegistry Реестр дескрипторов.
  /// @return План (только при отсутствии ошибок) и сообщения планирования.
  PlanResult build(const abm::config::SimulationConfig& config, const abm::core::DescriptorRegistry& descriptorsRegistry);

private:
  /// Добавить ошибку в сообщения.
  /// @param label Сущность, к которой относится сообщение.
  /// @param text Что не так.
  void addError(std::string_view label, std::string_view text);

  /// Добавить предупреждение в сообщения.
  /// @copydetails addError
  void addWarning(std::string_view label, std::string_view text);

  /// Найти все поля с таким именем без сообщений.
  /// @param fieldName Имя поля из конфига.
  /// @param components Компоненты модели — область поиска.
  /// @return Найденные ссылки на поля.
  std::vector<abm::core::FieldReference>
  findFieldReferences(std::string_view fieldName,
                      const std::vector<abm::core::ComponentDescriptor>& components) const;

  /// Найти единственное поле по имени среди компонентов модели.
  /// @param label Сущность, к которой относится сообщение.
  /// @param fieldName Имя поля из конфига.
  /// @param components Компоненты модели — область поиска.
  /// @return Ссылка на поле или nullopt, если поля нет или их несколько (сообщение добавлено).
  std::optional<abm::core::FieldReference>
  resolveFieldReference(std::string_view label, std::string_view fieldName,
                        const std::vector<abm::core::ComponentDescriptor>& components);

  /// Привести значение к типу поля на этапе планирования.
  /// @param source Значение выражения.
  /// @param label Сущность, к которой относится сообщение.
  /// @param fieldType Тип поля компонента.
  /// @param out[out] Значение точного типа поля.
  /// @return true, если значение совместимо с полем.
  bool convertToField(const abm::core::Value& source, std::string_view label, const entt::meta_type& fieldType,
                      abm::core::Value& out);

  /// Найти поле по имени и проверить, что в него можно писать параметром.
  /// @param key Имя параметра из конфига.
  /// @param label Сущность, к которой относится сообщение.
  /// @param components Компоненты модели — область видимости ключа.
  /// @return Ссылка на поле или nullopt, если писать нельзя (сообщение добавлено).
  std::optional<abm::core::FieldReference>
  resolveWritableField(std::string_view key, std::string_view label,
                       const std::vector<abm::core::ComponentDescriptor>& components);

  /// Собрать биндинг из значения конфига: выражение или литерал нужного типа.
  /// @param field Поле-приёмник.
  /// @param fieldType Тип поля-приёмника.
  /// @param source Значение параметра из конфига.
  /// @param label Сущность, к которой относится сообщение.
  /// @param components Компоненты модели — область видимости полей выражения.
  /// @param descriptors Реестр механизмов выражений.
  /// @return Биндинг или nullopt при ошибке (сообщение добавлено).
  std::optional<Binding>
  makeBinding(const abm::core::FieldReference& field, const entt::meta_type& fieldType,
              const abm::config::Value& source, std::string_view label,
              const std::vector<abm::core::ComponentDescriptor>& components,
              const abm::core::DescriptorRegistry& descriptors);

  /// Собрать начальное значение dynamic-параметра.
  /// @param source Значение `initial` из конфига.
  /// @param fieldType Тип поля-приёмника.
  /// @param label Сущность, к которой относится сообщение.
  /// @param components Компоненты модели — область видимости полей выражения.
  /// @param descriptors Реестр механизмов выражений.
  /// @return Выражение начального значения или nullopt при ошибке (сообщение добавлено).
  std::optional<std::shared_ptr<const abm::expr::Expression>>
  makeInitial(const abm::config::Value& source, const entt::meta_type& fieldType, std::string_view label,
              const std::vector<abm::core::ComponentDescriptor>& components,
              const abm::core::DescriptorRegistry& descriptors);

  /// Вычислить static-биндинг и заменить выражение литералом.
  /// @param binding Биндинг в режиме Static.
  /// @param fieldType Тип поля-приёмника.
  /// @param label Сущность, к которой относится сообщение.
  /// @return Биндинг с литералом или nullopt при ошибке (сообщение добавлено).
  std::optional<Binding>
  evaluateStaticBinding(Binding binding, const entt::meta_type& fieldType, std::string_view label);

  /// Разобранная спецификация параметра.
  struct ParsedParam
  {
    abm::config::Value value;                ///< Значение или выражение.
    BindingMode mode{BindingMode::Static};   ///< Режим вычисления.
    std::optional<abm::config::Value> initial; ///< Начальное значение dynamic-параметра.
  }; // struct ParsedParam

  /// Разобрать `{value, mode}` или скалярное значение параметра.
  /// @param source Значение из конфига.
  /// @param label Сущность для сообщений.
  /// @return Спецификация или nullopt при ошибке.
  std::optional<ParsedParam> parseParamSpec(const abm::config::Value& source, std::string_view label);

  /// Разрешить ключ `params` в поле компонента модели.
  /// @param key Имя параметра из конфига.
  /// @param value Значение параметра.
  /// @param components Компоненты модели — область видимости ключа.
  /// @param descriptors Реестр механизмов выражений.
  /// @return Биндинг или nullopt, если ключ не разрешился (сообщение добавлено).
  std::optional<Binding> resolveBinding(std::string_view key, const abm::config::Value& value,
                                        const std::vector<abm::core::ComponentDescriptor>& components,
                                        const abm::core::DescriptorRegistry& descriptors);

  /// Заменить синтаксическое дерево деревом с разрешёнными вызовами.
  /// @param node Узел синтаксического дерева.
  /// @param descriptors Реестр механизмов выражений.
  /// @param components Компоненты модели — область видимости полей.
  /// @param label Сущность, к которой относится сообщение.
  /// @return Разрешённый узел или nullptr при ошибке (сообщение добавлено).
  std::shared_ptr<const abm::expr::Expression::Node>
  compileNode(const abm::expr::Expression::Node& node, const abm::core::DescriptorRegistry& descriptors,
              const std::vector<abm::core::ComponentDescriptor>& components, std::string_view label);

  /// Разрешить метрику в поле компонента модели.
  /// @param metric Метрика из конфига.
  /// @param components Компоненты модели — область видимости имени поля.
  /// @param descriptorsRegistry Реестр дескрипторов.
  /// @return Биндинг или nullopt, если метрика не разрешилась (сообщение добавлено).
  std::optional<MetricBinding> resolveMetric(const abm::config::Metric& metric,
                                             const std::vector<abm::core::ComponentDescriptor>& components,
                                             const abm::core::DescriptorRegistry& descriptorsRegistry);

  /// Проверить и перенести популяцию в план.
  /// @param agents Описание агентов из конфига.
  /// @param plan[out] План, в который записывается число агентов.
  void applyAgentsToPlan(const abm::config::AgentsConfig& agents, SimulationPlan& plan);

  /// Проверить и перенести мастер-сид и сиды потоков в план.
  /// @param random Блок `random`: мастер-сид и сиды потоков по именам.
  /// @param plan[out] План, в который записываются сиды.
  void applyRandomToPlan(const std::map<std::string, abm::config::Value>& random, SimulationPlan& plan);

  /// Дополнить план составом модели и её биндингами.
  /// @param config Разобранный конфиг — источник параметров и метрик.
  /// @param model Дескриптор выбранной модели.
  /// @param descriptorsRegistry Реестр дескрипторов.
  /// @param plan[out] План, который дополняется.
  void applyModelToPlan(const abm::config::SimulationConfig& config, const abm::core::ModelDescriptor& model,
                        const abm::core::DescriptorRegistry& descriptorsRegistry, SimulationPlan& plan);

  std::vector<abm::common::Message> m_messages; ///< Сообщения текущего планирования.
}; // class Planner

} // namespace abm::plan
