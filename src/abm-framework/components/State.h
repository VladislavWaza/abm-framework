#pragma once

namespace abm::components
{

/// Общее изменяемое состояние агента.
struct State
{
  bool adopted; ///< Принял ли агент инновацию.
};

} // namespace abm::components
