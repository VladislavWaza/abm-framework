#include "plan/SimulationPlan.h"

namespace abm::plan
{

bool PlanResult::hasErrors() const
{
  return abm::common::hasErrors(messages);
}

} // namespace abm::plan
