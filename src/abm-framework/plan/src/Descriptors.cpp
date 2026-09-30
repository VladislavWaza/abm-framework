#include "plan/Descriptors.h"

namespace abm::plan
{

bool runsEarlier(const SystemDescriptor& left, const SystemDescriptor& right)
{
  if(left.phase != right.phase)
    return left.phase < right.phase;

  return left.priority < right.priority;
}

} // namespace abm::plan
