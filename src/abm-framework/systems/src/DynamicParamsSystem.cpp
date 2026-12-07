#include "systems/DynamicParamsSystem.h"

#include <cassert>
#include <utility>

#include "core/Reflection.h"
#include "expr/RuntimeContext.h"

namespace abm::systems
{

DynamicParamsSystem::DynamicParamsSystem(std::vector<abm::plan::Binding> bindings)
  : m_bindings{std::move(bindings)}
{
  m_values.reserve(m_bindings.size());
}

void DynamicParamsSystem::run(abm::core::registry& registry)
{
  if(m_bindings.empty())
    return;

  // TODO(ABM_21): брать агентов из AgentGroups, а не из первого storage binding.
  auto* firstStorage = registry.storage(m_bindings.front().component);
  assert(firstStorage != nullptr);

  for(const abm::core::entity agent : *firstStorage)
  {
    m_values.clear();

    for(const abm::plan::Binding& binding : m_bindings)
    {
      const abm::expr::RuntimeContext context{registry, agent};
      m_values.push_back(binding.expression->evaluate(context));
    }

    // TODO(ABM_19): перевести обновление параметров на общий Accessor/BufferTable,
    // когда появится двойной буфер компонентов.
    for(std::size_t index = 0; index < m_bindings.size(); ++index)
    {
      const abm::plan::Binding& binding = m_bindings[index];

      auto* storage = registry.storage(binding.component);
      assert(storage != nullptr);

      void* instance = storage->value(agent);
      assert(instance != nullptr);

      entt::meta_any component = entt::resolve(binding.component).from_void(instance);
      assert(binding.write != nullptr);
      const bool written = binding.write(component, binding.field, m_values[index]);
      assert(written);
      static_cast<void>(written);
    }
  }
}

} // namespace abm::systems
