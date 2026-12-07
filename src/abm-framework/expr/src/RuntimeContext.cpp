#include "expr/RuntimeContext.h"

#include <cassert>

#include "core/Reflection.h"
#include "core/Step.h"

namespace abm::expr
{

RuntimeContext::RuntimeContext(core::registry& registry, const core::entity agent)
  : m_registry{registry}
  , m_agent{agent}
{
}

core::Value RuntimeContext::field(const core::FieldReference& field) const
{
  assert(field.read != nullptr);

  auto* storage = m_registry.storage(field.component);
  assert(storage != nullptr);

  void* instance = storage->value(m_agent);
  assert(instance != nullptr);

  entt::meta_any component = entt::resolve(field.component).from_void(instance);
  const entt::meta_any value = core::metaGet(component, field.field);
  assert(value);

  return field.read(value);
}

std::int64_t RuntimeContext::step() const
{
  return m_registry.ctx().get<core::Step>().value;
}

} // namespace abm::expr
