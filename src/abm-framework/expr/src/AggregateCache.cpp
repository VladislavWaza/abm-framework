#include "expr/AggregateCache.h"

#include <cassert>
#include <memory>

#include "core/Reflection.h"
#include "core/Step.h"

namespace abm::expr
{

core::Value AggregateCache::aggregate(core::registry& registry, const core::AggregationDescriptor& descriptor,
                                      const core::FieldReference& field, const entt::meta_type& fieldType)
{
  assert(field.read != nullptr);
  assert(descriptor.create != nullptr);

  const std::int64_t step = registry.ctx().get<core::Step>().value;

  if(step != m_step)
  {
    m_step = step;
    m_entries.clear();
  }

  for(const Entry& entry : m_entries)
  {
    if(entry.create == descriptor.create && entry.component == field.component && entry.field == field.field)
      return entry.value;
  }

  auto* storage = registry.storage(field.component);
  assert(storage != nullptr);

  std::unique_ptr<core::Aggregation> aggregation = descriptor.create(fieldType);
  assert(aggregation != nullptr);

  for(const core::entity entity : *storage)
  {
    const void* instance = storage->value(entity);
    assert(instance != nullptr);

    aggregation->add(field.read(instance));
  }

  const core::Value value = aggregation->result();
  m_entries.push_back(Entry{descriptor.create, field.component, field.field, value});

  return value;
}

} // namespace abm::expr
