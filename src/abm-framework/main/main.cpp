#include "core/DescriptorRegistry.h"
#include "core/SystemRegistry.h"
#include "main/RegisterAll.h"

int main()
{
  abm::core::SystemRegistry systems;
  abm::core::DescriptorRegistry descriptors;

  abm::registerAll(systems, descriptors);
}
