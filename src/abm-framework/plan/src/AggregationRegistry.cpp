#include "plan/AggregationRegistry.h"

#include <utility>

namespace abm::plan
{

void AggregationRegistry::registerAggregation(std::string name)
{
  m_aggregations.insert(std::move(name));
}

bool AggregationRegistry::contains(const std::string_view name) const
{
  return m_aggregations.contains(std::string{name});
}

void registerBuiltinAggregations(AggregationRegistry& registry)
{
  registry.registerAggregation("count");
  registry.registerAggregation("share");
  registry.registerAggregation("sum");
}

} // namespace abm::plan
