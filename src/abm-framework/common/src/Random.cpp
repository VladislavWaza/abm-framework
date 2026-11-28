#include "common/Random.h"

#include <cassert>

namespace abm::common
{

Random::Random(const std::uint64_t seed)
  : m_seed{seed}
  , m_engine{seed}
{
}

double Random::uniform()
{
  return std::uniform_real_distribution<double>{0.0, 1.0}(m_engine);
}

bool Random::bernoulli(const double probability)
{
  assert(probability >= 0.0 && probability <= 1.0);

  return std::bernoulli_distribution{probability}(m_engine);
}

std::uint64_t Random::seed() const
{
  return m_seed;
}

Random& seedRandom(abm::core::registry& reg, const std::uint64_t seed)
{
  return reg.ctx().emplace_or_replace<Random>(seed);
}

Random& randomOf(abm::core::registry& reg)
{
  return reg.ctx().get<Random>();
}

const Random& randomOf(const abm::core::registry& reg)
{
  return reg.ctx().get<Random>();
}

} // namespace abm::common
