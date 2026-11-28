#include "sim/Runner.h"

#include "core/Step.h"
#include "core/System.h"

namespace abm::sim
{

void Runner::run(Simulation& simulation) const
{
  for(std::int64_t step = 0; step < simulation.steps(); ++step)
  {
    simulation.registry().ctx().insert_or_assign(abm::core::Step{step});

    for(const std::unique_ptr<abm::core::System>& system : simulation.systems())
      system->run(simulation.registry());
  }
}

} // namespace abm::sim
