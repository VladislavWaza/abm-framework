#pragma once

#include "plan/SimulationPlan.h"
#include "sim/Simulation.h"

namespace abm::sim
{

/// Собирает мир из плана симуляции.
class SimulationBuilder
{
public:
  /// Собрать мир по плану.
  /// @param plan План симуляции.
  /// @return Построенный мир.
  Simulation build(const abm::plan::SimulationPlan& plan) const;
}; // class SimulationBuilder

} // namespace abm::sim
