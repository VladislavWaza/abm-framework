#include "core/Descriptors.h"

namespace abm::core
{

Aggregation::~Aggregation() = default;

bool runsEarlier(const SystemDescriptor& left, const SystemDescriptor& right)
{
  if(left.phase != right.phase)
    return left.phase < right.phase;

  return left.priority < right.priority;
}

} // namespace abm::core
