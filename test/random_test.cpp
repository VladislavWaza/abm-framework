#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "common/Random.h"
#include "core/entity.h"

namespace
{

/// Снять последовательность равномерных значений.
std::vector<double> uniformDraws(abm::common::Random& random, const int count)
{
  std::vector<double> values;
  values.reserve(static_cast<std::size_t>(count));

  for(int index = 0; index < count; ++index)
    values.push_back(random.uniform());

  return values;
}

} // namespace

/// @brief Одинаковый сид даёт одинаковую последовательность.
TEST(Random, SameSeedProducesSameSequence)
{
  abm::common::Random first{42};
  abm::common::Random second{42};

  EXPECT_EQ(uniformDraws(first, 100), uniformDraws(second, 100));
}

/// @brief Источник из контекста использует тот же сид, что и отдельный Random.
TEST(Random, CtxResourceUsesSeed)
{
  abm::core::registry world;
  abm::common::Random& seeded = abm::common::seedRandom(world, 123);

  EXPECT_EQ(&seeded, &abm::common::randomOf(world));

  const abm::core::registry& constWorld = world;
  EXPECT_EQ(static_cast<const abm::common::Random*>(&seeded), &abm::common::randomOf(constWorld));

  abm::common::Random expected{123};

  EXPECT_EQ(uniformDraws(expected, 100), uniformDraws(seeded, 100));
}

/// @brief Повторный seedRandom с тем же сидом начинает ту же последовательность.
TEST(Random, ReseedingRestartsSequence)
{
  abm::core::registry world;

  abm::common::seedRandom(world, 7);
  const std::vector<double> first = uniformDraws(abm::common::randomOf(world), 32);

  abm::common::seedRandom(world, 7);
  const std::vector<double> second = uniformDraws(abm::common::randomOf(world), 32);

  EXPECT_EQ(first, second);
}
