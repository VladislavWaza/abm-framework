#pragma once

#include "core/Reflection.h"

namespace abm::components
{

/// Общее изменяемое состояние агента.
struct State
{
  bool adopted; ///< Принял ли агент инновацию.
};

} // namespace abm::components

namespace abm::core
{

/// Описание состояния агента: поле пишет модель, читают мета-механизмы (право Read по умолчанию).
template<>
struct Traits<abm::components::State>
{
  static constexpr std::string_view name = "state";

  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<abm::components::State>().data<&abm::components::State::adopted>("adopted"_hs);
  }
}; // struct Traits<abm::components::State>

} // namespace abm::core
