#pragma once

#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include "core/Phase.h"
#include "core/entity.h"

namespace abm::core
{

/// Дескриптор компонента: чем он виден мета-механизмам и как его вставить в реестр.
struct ComponentDescriptor
{
  entt::id_type id;                   ///< Идентификатор типа компонента.
  void (*reflect)();                  ///< Регистрация мета-полей с правами.
  void (*emplace)(registry&, entity); ///< Вставка компонента в реестр для сущности.
}; // struct ComponentDescriptor

/// Размещение системы в шаге моделирования.
struct SystemDescriptor
{
  std::string name; ///< Имя системы в реестре систем.
  Phase phase;      ///< Фаза, в которой она выполняется.
  int priority;     ///< Порядок внутри фазы: меньше — раньше.
}; // struct SystemDescriptor

/// Состав модели: что она добавляет в симуляцию.
struct ModelDescriptor
{
  std::vector<ComponentDescriptor> components;   ///< Компоненты модели; они же — область видимости её параметров.
  std::vector<SystemDescriptor> systems;         ///< Системы модели с их местом в шаге.
  std::vector<entt::id_type> bufferedComponents; ///< Компоненты модели, которым нужен двойной буфер.
}; // struct ModelDescriptor

/// Произвести размещение системы из её класса: фаза и приоритет — его static constexpr.
/// @param name Имя системы в реестре систем.
/// @return Дескриптор системы с её местом в шаге.
template<typename S>
[[nodiscard]] SystemDescriptor system(std::string name)
{
  return SystemDescriptor{.name = std::move(name), .phase = S::PHASE, .priority = S::PRIORITY};
}

/// Идёт ли система `left` раньше `right` в шаге: по фазе, затем по приоритету.
/// @param left Система-кандидат.
/// @param right Система, с которой сравнивают.
/// @return true, если `left` выполняется раньше `right`.
bool runsEarlier(const SystemDescriptor& left, const SystemDescriptor& right);

} // namespace abm::core
