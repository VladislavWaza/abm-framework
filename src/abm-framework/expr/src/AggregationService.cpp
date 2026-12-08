#include "expr/AggregationService.h"

#include <cassert>
#include <memory>

#include "core/Reflection.h"
#include "core/Step.h"

namespace abm::expr
{

core::Value AggregationService::aggregate(core::registry& registry, const core::AggregationDescriptor& descriptor,
                                          const core::FieldReference& field, const entt::meta_type& fieldType)
{
  assert(field.read != nullptr);
  assert(descriptor.create != nullptr);

  const std::int64_t step = registry.ctx().get<core::Step>().value;

  if(step != m_step)
  {
    m_step = step;
    invalidate();
  }

  Entry& entry = entryFor(descriptor, field);

  if(entry.valid)
    return entry.value;

  if(entry.accumulator == nullptr)
    entry.accumulator = descriptor.create(fieldType);

  auto* storage = registry.storage(field.component);
  assert(storage != nullptr);

  for(const core::entity entity : *storage)
  {
    const void* instance = storage->value(entity);
    assert(instance != nullptr);

    entry.accumulator->add(field.read(instance));
  }

  entry.value = entry.accumulator->result();
  entry.valid = true;

  return entry.value;
}

void AggregationService::invalidate()
{
  for(Entry& entry : m_entries)
  {
    if(entry.accumulator != nullptr)
      entry.accumulator->reset();

    entry.valid = false;
  }
}

AggregationService::Entry& AggregationService::entryFor(const core::AggregationDescriptor& descriptor,
                                                        const core::FieldReference& field)
{
  for(Entry& entry : m_entries)
  {
    if(entry.create == descriptor.create && entry.component == field.component && entry.field == field.field)
      return entry;
  }

  m_entries.push_back(Entry{descriptor.create, field.component, field.field, nullptr, core::Value{}, false});

  return m_entries.back();
}

} // namespace abm::expr
