#pragma once

#include "core/Phase.h"
#include "core/System.h"

namespace abm::systems
{

/// Система модели Басса: принятие по внешнему и внутреннему влиянию.
class BassSystem final : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::Decision; ///< Фаза системы.
  static constexpr int PRIORITY = 0;                                     ///< Порядок внутри фазы.

  /// Выполнить шаг Басса: непринявшие агенты решают по вероятности p + q·доля_принявших.
  /// @param registry Реестр симуляции.
  void run(abm::core::registry& registry) override;
}; // class BassSystem

} // namespace abm::systems
