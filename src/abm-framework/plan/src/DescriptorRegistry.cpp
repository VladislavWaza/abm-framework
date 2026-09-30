#include "plan/DescriptorRegistry.h"

#include <utility>

namespace abm::plan
{

void DescriptorRegistry::registerDescriptor(std::string name, ModelDescriptor descriptor)
{
  m_descriptors.insert_or_assign(std::move(name), std::move(descriptor));
}

const ModelDescriptor* DescriptorRegistry::get(const std::string_view name) const
{
  const auto found = m_descriptors.find(std::string{name});

  return found == m_descriptors.end() ? nullptr : &found->second;
}

} // namespace abm::plan
