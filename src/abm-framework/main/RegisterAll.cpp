#include "main/RegisterAll.h"

namespace abm
{

void registerAll(abm::core::DescriptorRegistry& descriptors)
{
  // TODO ABM_10: descriptors.registerModelDescriptor("bass", abm::core::ModelDescriptor{...});

  abm::core::registerBuiltinAggregations(descriptors);
}

} // namespace abm
