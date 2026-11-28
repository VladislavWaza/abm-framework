#pragma once

#include <cstdint>

namespace abm::core
{

/// Номер текущего шага прогона.
struct Step
{
  std::int64_t value{}; ///< Номер шага, начиная с нуля.
}; // struct Step

} // namespace abm::core
