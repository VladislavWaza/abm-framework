#include "expr/RuntimeContext.h"

#include <cassert>
#include <memory>

#include "common/Random.h"
#include "core/Reflection.h"
#include "core/Step.h"

namespace abm::expr
{

RuntimeContext::RuntimeContext(core::registry& registry, const core::entity agent, common::Random& random)
  : m_registry{registry}
  , m_agent{agent}
  , m_random{random}
{
}

core::Value RuntimeContext::field(const core::FieldReference& field) const
{
  assert(field.read != nullptr);

  auto* storage = m_registry.storage(field.component);
  assert(storage != nullptr);

  const void* instance = storage->value(m_agent);
  assert(instance != nullptr);

  return field.read(instance);
}

std::int64_t RuntimeContext::step() const
{
  return m_registry.ctx().get<core::Step>().value;
}

core::Value RuntimeContext::aggregate(const core::AggregationDescriptor& descriptor,
                                      const core::FieldReference& field,
                                      const entt::meta_type& fieldType) const
{
  assert(field.read != nullptr);

  auto* storage = m_registry.storage(field.component);
  assert(storage != nullptr);

  std::unique_ptr<core::Aggregation> aggregation = descriptor.create(fieldType);
  assert(aggregation != nullptr);

  for(const core::entity entity : *storage)
  {
    const void* instance = storage->value(entity);
    assert(instance != nullptr);

    aggregation->add(field.read(instance));
  }

  return aggregation->result();
}

common::Random* RuntimeContext::rng()
{
  return &m_random;
}

} // namespace abm::expr
