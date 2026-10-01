#include "main/RegisterAll.h"

namespace abm
{

void registerAll(abm::core::SystemRegistry&, abm::core::DescriptorRegistry& descriptors)
{
  // ABM_10: systems.registerSystem<BassSystem>("bass");
  // ABM_10: descriptors.registerDescriptor("bass", abm::core::ModelDescriptor{...});

  abm::core::registerBuiltinAggregations(descriptors);
}

} // namespace abm
