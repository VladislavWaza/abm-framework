#pragma once

#include "core/Reflection.h"

namespace abm::components
{

/// Параметры модели Басса.
struct BassParams
{
  double p; ///< Интенсивность внешнего влияния (инноваторы).
  double q; ///< Интенсивность внутреннего влияния (имитаторы).
};

} // namespace abm::components

namespace abm::core
{

/// Описание параметров Басса: оба поля задаются из конфига и читаются статистикой.
template<>
struct Traits<abm::components::BassParams>
{
  static void reflect()
  {
    using namespace entt::literals;

    auto factory = entt::meta<abm::components::BassParams>();
    registerField<abm::components::BassParams, &abm::components::BassParams::p>(factory, "p"_hs,
                                                                                FieldAccess::ReadWrite);
    registerField<abm::components::BassParams, &abm::components::BassParams::q>(factory, "q"_hs,
                                                                                FieldAccess::ReadWrite);
  }
}; // struct Traits<abm::components::BassParams>

} // namespace abm::core
