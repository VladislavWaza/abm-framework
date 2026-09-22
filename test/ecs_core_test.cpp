#include <type_traits>

#include <gtest/gtest.h>

#include "components/BassParams.h"
#include "components/State.h"
#include "core/Phase.h"
#include "core/entity.h"
#include "sim/System.h"

namespace
{

static_assert(std::is_abstract_v<abm::sim::System>, "System must be abstract");

class StubSystem final : public abm::sim::System
{
public:
  void run(abm::core::registry&) override
  {
  }

  abm::core::Phase phase() const override
  {
    return abm::core::Phase::Decision;
  }

  int priority() const override
  {
    return 0;
  }
}; // class StubSystem

TEST(EcsCore, InsertsStateAndBassParamsIntoRegistry)
{
  abm::core::registry reg;
  const auto e = reg.create();

  reg.emplace<abm::components::State>(e, abm::components::State{false});
  reg.emplace<abm::components::BassParams>(e, abm::components::BassParams{0.01, 0.05});

  EXPECT_FALSE(reg.get<abm::components::State>(e).adopted);
  EXPECT_DOUBLE_EQ(0.01, reg.get<abm::components::BassParams>(e).p);
  EXPECT_DOUBLE_EQ(0.05, reg.get<abm::components::BassParams>(e).q);
}

TEST(EcsCore, ConcreteSystemInstantiatesWithPhaseAndPriority)
{
  const StubSystem system;

  EXPECT_EQ(abm::core::Phase::Decision, system.phase());
  EXPECT_EQ(0, system.priority());
}

} // namespace
