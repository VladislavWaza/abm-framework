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
  static constexpr std::string_view name = "bass_params";

  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<abm::components::BassParams>()
      .data<&abm::components::BassParams::p>("p"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite)
      .data<&abm::components::BassParams::q>("q"_hs).prop(ACCESS_PROP, FieldAccess::ReadWrite);
  }
}; // struct Traits<abm::components::BassParams>

} // namespace abm::core
