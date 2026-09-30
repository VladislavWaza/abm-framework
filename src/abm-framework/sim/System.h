#pragma once

#include "core/entity.h"

namespace abm::sim
{

/// Абстрактный интерфейс системы: единица пошаговой логики над реестром.
class System
{
public:
  virtual ~System() = default;

  /// Выполнить логику системы на текущем шаге.
  virtual void run(abm::core::registry& registry) = 0;
}; // class System

} // namespace abm::sim
