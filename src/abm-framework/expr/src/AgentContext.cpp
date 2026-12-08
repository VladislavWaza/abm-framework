#include "expr/AgentContext.h"

#include <cassert>
#include <memory>

#include "common/Random.h"
#include "core/Reflection.h"
#include "core/Step.h"
#include "expr/AggregationService.h"

namespace abm::expr
{

AgentContext::AgentContext(core::registry& registry, const core::entity agent, common::Random& random)
  : m_registry{registry}
  , m_agent{agent}
  , m_random{random}
{
}

core::Value AgentContext::field(const core::FieldReference& field) const
{
  assert(field.read != nullptr);

  auto* storage = m_registry.storage(field.component);
  assert(storage != nullptr);

  const void* instance = storage->value(m_agent);
  assert(instance != nullptr);

  return field.read(instance);
}

std::int64_t AgentContext::step() const
{
  return m_registry.ctx().get<core::Step>().value;
}

core::Value AgentContext::aggregate(const core::AggregationDescriptor& descriptor,
                                    const core::FieldReference& field,
                                    const entt::meta_type& fieldType) const
{
  return m_registry.ctx().get<std::shared_ptr<AggregationService>>()->aggregate(m_registry, descriptor, field,
                                                                                 fieldType);
}

common::Random* AgentContext::rng()
{
  return &m_random;
}

} // namespace abm::expr
