#pragma once

#include "sim/Simulation.h"

namespace abm::sim
{

/// Выполняет шаги симуляции.
class Runner
{
public:
  /// Выполнить все шаги плана.
  /// @param simulation Построенный мир.
  void run(Simulation& simulation) const;
}; // class Runner

} // namespace abm::sim
