#include <type_traits>

#include <gtest/gtest.h>

#include "components/BassParams.h"
#include "components/State.h"
#include "core/System.h"
#include "core/entity.h"

namespace
{

static_assert(std::is_abstract_v<abm::core::System>, "System must be abstract");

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

} // namespace
