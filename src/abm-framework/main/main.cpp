#include "core/DescriptorRegistry.h"
#include "main/RegisterAll.h"

int main()
{
  abm::core::DescriptorRegistry descriptors;

  abm::registerAll(descriptors);
}
