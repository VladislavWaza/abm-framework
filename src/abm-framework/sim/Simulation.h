#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "core/System.h"
#include "core/entity.h"

namespace abm::sim
{

/// Построенный мир: реестр и системы в порядке выполнения.
class Simulation
{
public:
  /// Создать мир из готовых частей.
  /// @param world Состояние мира.
  /// @param systems Системы в порядке выполнения.
  /// @param steps Число шагов прогона.
  Simulation(abm::core::registry world, std::vector<std::unique_ptr<abm::core::System>> systems,
             std::int64_t steps)
    : m_registry{std::move(world)}
    , m_systems{std::move(systems)}
    , m_steps{steps}
  {
  }

  /// Реестр мира.
  /// @return Реестр, в котором живут агенты и ресурсы.
  abm::core::registry& registry()
  {
    return m_registry;
  }

  /// Реестр мира.
  /// @copydetails registry
  const abm::core::registry& registry() const
  {
    return m_registry;
  }

  /// Системы в порядке выполнения.
  /// @return Системы, которые вызываются на каждом шаге.
  std::vector<std::unique_ptr<abm::core::System>>& systems()
  {
    return m_systems;
  }

  /// Системы в порядке выполнения.
  /// @copydetails systems
  const std::vector<std::unique_ptr<abm::core::System>>& systems() const
  {
    return m_systems;
  }

  /// Число шагов прогона.
  /// @return Число шагов, заданное планом.
  std::int64_t steps() const
  {
    return m_steps;
  }

private:
  abm::core::registry m_registry;                            ///< Состояние мира.
  std::vector<std::unique_ptr<abm::core::System>> m_systems; ///< Системы в порядке выполнения.
  std::int64_t m_steps;                                      ///< Число шагов прогона.
}; // class Simulation

} // namespace abm::sim
