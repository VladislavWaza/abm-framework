#pragma once

#include <string>
#include <vector>

#include <entt/entt.hpp>

#include "core/Phase.h"
#include "core/Reflection.h"

namespace abm::plan
{

/// Размещение системы в шаге моделирования.
struct SystemDescriptor
{
  std::string name;       ///< Имя системы в реестре систем.
  abm::core::Phase phase; ///< Фаза, в которой она выполняется.
  int priority;           ///< Порядок внутри фазы: меньше — раньше.
}; // struct SystemDescriptor

/// Состав модели: что она добавляет в симуляцию.
struct ModelDescriptor
{
  std::vector<abm::core::ComponentDescriptor> components; ///< Компоненты модели; они же — область видимости её параметров.
  std::vector<SystemDescriptor> systems;                  ///< Системы модели с их местом в шаге.
  std::vector<entt::id_type> bufferedComponents;          ///< Компоненты модели, которым нужен двойной буфер.
}; // struct ModelDescriptor

/// Идёт ли система `left` раньше `right` в шаге: по фазе, затем по приоритету.
/// @param left Система-кандидат.
/// @param right Система, с которой сравнивают.
/// @return true, если `left` выполняется раньше `right`.
bool runsEarlier(const SystemDescriptor& left, const SystemDescriptor& right);

} // namespace abm::plan
