#include "core/SystemRegistry.h"

namespace abm::core
{

std::unique_ptr<System> SystemRegistry::create(const std::string_view name) const
{
  const auto found = m_factories.find(std::string{name});

  return found == m_factories.end() ? nullptr : found->second();
}

} // namespace abm::core
