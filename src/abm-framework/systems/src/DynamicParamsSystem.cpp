#include "systems/DynamicParamsSystem.h"

#include <cassert>
#include <utility>
#include <vector>

#include "common/Random.h"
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
  using Storage = abm::core::registry::common_type;

  std::vector<Storage*> storages;
  storages.reserve(m_bindings.size());

  for(const abm::plan::Binding& binding : m_bindings)
  {
    Storage* storage = registry.storage(binding.component);
    assert(storage != nullptr);
    storages.push_back(storage);
  }

  for(const abm::core::entity agent : *storages.front())
  {
    abm::expr::RuntimeContext context{
      registry, agent, abm::common::randomOf(registry, abm::common::RandomStream::DynamicParameters)};

    m_values.clear();

    for(const abm::plan::Binding& binding : m_bindings)
      m_values.push_back(binding.expression->evaluate(context));

    // TODO(ABM_19): перевести обновление параметров на общий Accessor/BufferTable,
    // когда появится двойной буфер компонентов.
    for(std::size_t index = 0; index < m_bindings.size(); ++index)
    {
      void* instance = storages[index]->value(agent);
      assert(instance != nullptr);
      assert(m_bindings[index].write != nullptr);

      m_bindings[index].write(instance, m_values[index]);
    }
  }
}

} // namespace abm::systems
