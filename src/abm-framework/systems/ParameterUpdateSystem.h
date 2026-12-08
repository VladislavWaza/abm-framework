#pragma once

#include <vector>

#include "core/Phase.h"
#include "core/System.h"
#include "plan/SimulationPlan.h"

namespace abm::systems
{

/// Пересчитывает параметры агентов по их правилам обновления.
class ParameterUpdateSystem final : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::ParameterUpdate; ///< Фаза обновления.
  static constexpr int PRIORITY = 0;                                            ///< Порядок внутри фазы.

  /// Создать систему под набор обновляемых параметров.
  /// @param bindings Параметры, которые нужно обновлять на каждом шаге.
  explicit ParameterUpdateSystem(std::vector<abm::plan::Binding> bindings);

  /// Обновить параметры всех агентов.
  /// @param registry Реестр симуляции.
  void run(abm::core::registry& registry) override;

private:
  std::vector<abm::plan::Binding> m_bindings; ///< Обновляемые параметры.
  std::vector<abm::core::Value> m_values;     ///< Значения текущего агента.
}; // class ParameterUpdateSystem

} // namespace abm::systems
