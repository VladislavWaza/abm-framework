#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "common/Log.h"
#include "config/ConfigTypes.h"
#include "plan/AggregationRegistry.h"
#include "plan/BuildPlan.h"
#include "plan/DescriptorRegistry.h"

namespace abm::plan
{

/// Собирает BuildPlan из разобранного конфига и реестров.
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
  /// Добавить ошибку в сообщения.
  /// @param path Путь по конфигу.
  /// @param text Что не так.
  void addError(std::string_view path, std::string_view text);

  /// Добавить предупреждение в сообщения.
  /// @copydetails addError
  void addWarning(std::string_view path, std::string_view text);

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

  std::vector<abm::common::Message> m_messages; ///< Сообщения текущего планирования.
}; // class Planner

} // namespace abm::plan
