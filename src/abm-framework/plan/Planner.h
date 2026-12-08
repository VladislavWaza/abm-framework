#pragma once

#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include "common/Log.h"
#include "config/ConfigTypes.h"
#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"
#include "plan/SimulationPlan.h"

namespace abm::plan
{

/// Собирает SimulationPlan из разобранного конфига и реестров.
class Planner
{
public:
  /// Собрать план симуляции.
  /// @param config Разобранный конфиг.
  /// @param descriptorsRegistry Реестр механизмов.
  /// @return План (только при отсутствии ошибок) и сообщения планирования.
  PlanResult build(const abm::config::SimulationConfig& config,
                   const abm::core::DescriptorRegistry& descriptorsRegistry);

private:
  /// Добавить ошибку в сообщения.
  /// @param label Сущность, к которой относится сообщение.
  /// @param text Что не так.
  void addError(std::string_view label, std::string_view text);

  /// Добавить предупреждение в сообщения.
  /// @copydetails addError
  void addWarning(std::string_view label, std::string_view text);

  /// Проверить и перенести популяцию в план.
  /// @param agents Описание агентов из конфига.
  /// @param plan[out] План, в который записывается число агентов.
  void applyAgentsToPlan(const abm::config::AgentsConfig& agents, SimulationPlan& plan);

  /// Проверить и перенести мастер-сид и сиды потоков в план.
  /// @param random Блок `random`: мастер-сид и сиды потоков по именам.
  /// @param plan[out] План, в который записываются сиды.
  void applyRandomToPlan(const std::map<std::string, abm::config::Value>& random, SimulationPlan& plan);

  /// Дополнить план составом модели, параметрами и метриками.
  /// @param config Разобранный конфиг — источник параметров и метрик.
  /// @param model Дескриптор выбранной модели.
  /// @param descriptorsRegistry Реестр механизмов.
  /// @param plan[out] План, который дополняется.
  void applyModelToPlan(const abm::config::SimulationConfig& config, const abm::core::ModelDescriptor& model,
                        const abm::core::DescriptorRegistry& descriptorsRegistry, SimulationPlan& plan);

  std::vector<abm::common::Message> m_messages; ///< Сообщения текущего планирования.
}; // class Planner

} // namespace abm::plan
