#pragma once

namespace abm::components
{

/// Параметры модели Басса.
struct BassParams
{
  double p; ///< Интенсивность внешнего влияния (инноваторы).
  double q; ///< Интенсивность внутреннего влияния (имитаторы).
};

} // namespace abm::components
