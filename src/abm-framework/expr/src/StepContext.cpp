#include "expr/StepContext.h"

#include <cassert>
#include <memory>

#include "core/Reflection.h"
#include "core/Step.h"
#include "expr/AggregationService.h"

namespace abm::expr
{

StepContext::StepContext(core::registry& registry)
  : m_registry{registry}
{
}

core::Value StepContext::field(const core::FieldReference&) const
{
  assert(false);
  return core::Value{0.0};
}

std::int64_t StepContext::step() const
{
  return m_registry.ctx().get<core::Step>().value;
}

core::Value StepContext::aggregate(const core::AggregationDescriptor& descriptor,
                                   const core::FieldReference& field,
                                   const entt::meta_type& fieldType) const
{
  return m_registry.ctx().get<std::shared_ptr<AggregationService>>()->aggregate(m_registry, descriptor, field,
                                                                                 fieldType);
}

common::Random* StepContext::rng()
{
  assert(false);
  return nullptr;
}

} // namespace abm::expr
