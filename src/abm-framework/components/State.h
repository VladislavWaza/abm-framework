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
  static void reflect()
  {
    using namespace entt::literals;

    auto factory = entt::meta<abm::components::State>();
    registerField<abm::components::State, &abm::components::State::adopted>(factory, "adopted"_hs,
                                                                            FieldAccess::Read);
  }
}; // struct Traits<abm::components::State>

} // namespace abm::core
