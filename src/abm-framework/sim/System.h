#pragma once

#include "core/Phase.h"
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

  /// Фаза, к которой принадлежит система.
  virtual abm::core::Phase phase() const = 0;

  /// Приоритет внутри фазы.
  virtual int priority() const = 0;
}; // class System

} // namespace abm::sim
