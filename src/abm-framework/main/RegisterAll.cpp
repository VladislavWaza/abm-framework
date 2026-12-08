#include "main/RegisterAll.h"

#include "components/BassParams.h"
#include "components/State.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "expr/BuiltinExpressions.h"
#include "systems/BassSystem.h"

namespace abm
{

void registerAll(abm::core::DescriptorRegistry& descriptors)
{
  descriptors.registerModelDescriptor(
    "bass",
    abm::core::ModelDescriptor{
      .components = {abm::core::makeComponentDescriptor<abm::components::State>(),
                     abm::core::makeComponentDescriptor<abm::components::BassParams>()},
      .systems = {abm::core::makeSystemDescriptor<abm::systems::BassSystem>("bass")},
      .bufferedComponents = {},
    });

  abm::core::registerBuiltinAggregations(descriptors);
  abm::expr::registerBuiltinExpressions(descriptors);
}

} // namespace abm
