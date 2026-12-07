#pragma once

#include <vector>

#include "core/Phase.h"
#include "core/System.h"
#include "plan/SimulationPlan.h"

namespace abm::systems
{

/// Пересчитывает dynamic-параметры агентов по выражениям.
class DynamicParamsSystem final : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::ParameterUpdate; ///< Фаза обновления.
  static constexpr int PRIORITY = 0;                                            ///< Порядок внутри фазы.

  /// Создать систему под набор dynamic-параметров.
  /// @param bindings Параметры, которые нужно обновлять на каждом шаге.
  explicit DynamicParamsSystem(std::vector<abm::plan::Binding> bindings);

  /// Обновить dynamic-параметры всех агентов.
  /// @param registry Реестр симуляции.
  void run(abm::core::registry& registry) override;

private:
  std::vector<abm::plan::Binding> m_bindings; ///< Обновляемые параметры.
  std::vector<abm::core::Value> m_values;     ///< Значения текущего агента.
}; // class DynamicParamsSystem

} // namespace abm::systems
