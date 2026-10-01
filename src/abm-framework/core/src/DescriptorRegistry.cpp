#include "core/DescriptorRegistry.h"

#include <utility>

namespace abm::core
{

void DescriptorRegistry::registerModelDescriptor(std::string name, ModelDescriptor model)
{
  for(const ComponentDescriptor& component : model.components)
    component.reflect();

  m_models.insert_or_assign(std::move(name), std::move(model));
}

const ModelDescriptor* DescriptorRegistry::getModelDescriptor(const std::string_view name) const
{
  const auto found = m_models.find(std::string{name});

  return found == m_models.end() ? nullptr : &found->second;
}

void DescriptorRegistry::registerAggregation(std::string name)
{
  m_aggregations.insert(std::move(name));
}

bool DescriptorRegistry::containsAggregation(const std::string_view name) const
{
  return m_aggregations.contains(std::string{name});
}

void registerBuiltinAggregations(DescriptorRegistry& registry)
{
  registry.registerAggregation("count");
  registry.registerAggregation("mean");
  registry.registerAggregation("sum");
}

} // namespace abm::core
