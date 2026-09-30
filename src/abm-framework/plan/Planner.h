#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include <entt/entt.hpp>

#include "common/Log.h"
#include "config/ConfigTypes.h"
#include "core/Reflection.h"
#include "plan/AggregationRegistry.h"
#include "plan/DescriptorRegistry.h"
#include "plan/SimulationPlan.h"

namespace abm::plan
{

/// Собирает SimulationPlan из разобранного конфига и реестров.
class Planner
{
public:
  /// Собрать план симуляции.
  /// @param config Разобранный конфиг.
  /// @param descriptors Дескрипторы моделей.
  /// @param aggregations Известные агрегации метрик.
  /// @return План (только при отсутствии ошибок) и сообщения планирования.
  PlanResult build(const abm::config::SimulationConfig& config, const DescriptorRegistry& descriptors,
                   const AggregationRegistry& aggregations);

private:
  /// Поле компонента, найденное по имени.
  struct FieldMatch
  {
    entt::id_type component; ///< Тип компонента, у которого нашлось поле.
    entt::meta_data field;   ///< Мета-поле компонента.
  }; // struct FieldMatch

  /// Добавить ошибку в сообщения.
  /// @param path Путь по конфигу.
  /// @param text Что не так.
  void addError(std::string_view path, std::string_view text);

  /// Добавить предупреждение в сообщения.
  /// @copydetails addError
  void addWarning(std::string_view path, std::string_view text);

  /// Найти единственное поле по имени среди компонентов модели.
  /// @param path Путь ключа для сообщений.
  /// @param fieldId Хеш имени поля.
  /// @param components Компоненты модели — область поиска.
  /// @return Поле или nullopt, если поля нет или их несколько (сообщение добавлено).
  std::optional<FieldMatch> findField(std::string_view path, entt::id_type fieldId,
                                      const std::vector<abm::core::ComponentDescriptor>& components);

  /// Записать значение параметра в поле, приведя его к типу поля.
  /// @param source Значение из конфига.
  /// @param path Путь ключа для сообщений.
  /// @param fieldType Тип поля компонента.
  /// @param out[out] Значение точного типа поля.
  /// @return true, если значение совместимо с полем.
  bool convertToField(const abm::config::Value& source, std::string_view path, const entt::meta_type& fieldType,
                      entt::meta_any& out);

  /// Разрешить ключ `params` в поле компонента модели.
  /// @param key Имя параметра из конфига.
  /// @param value Значение параметра.
  /// @param components Компоненты модели — область видимости ключа.
  /// @return Биндинг или nullopt, если ключ не разрешился (сообщение добавлено).
  std::optional<Binding> resolveBinding(std::string_view key, const abm::config::Value& value,
                                        const std::vector<abm::core::ComponentDescriptor>& components);

  /// Разрешить метрику в поле компонента модели.
  /// @param metric Метрика из конфига.
  /// @param index Позиция метрики в списке — для пути в сообщениях.
  /// @param components Компоненты модели — область видимости имени поля.
  /// @param aggregations Известные агрегации.
  /// @return Биндинг или nullopt, если метрика не разрешилась (сообщение добавлено).
  std::optional<MetricBinding> resolveMetric(const abm::config::Metric& metric, std::size_t index,
                                             const std::vector<abm::core::ComponentDescriptor>& components,
                                             const AggregationRegistry& aggregations);

  /// Дополнить план составом модели и её биндингами.
  /// @param config Разобранный конфиг — источник параметров и метрик.
  /// @param model Дескриптор выбранной модели.
  /// @param aggregations Известные агрегации метрик.
  /// @param plan[out] План, который дополняется.
  void applyModelToPlan(const abm::config::SimulationConfig& config, const ModelDescriptor& model,
                        const AggregationRegistry& aggregations, SimulationPlan& plan);

  std::vector<abm::common::Message> m_messages; ///< Сообщения текущего планирования.
}; // class Planner

} // namespace abm::plan
