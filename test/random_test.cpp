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

/// Поток по его индексу в перечислении.
abm::common::RandomStream streamAt(const std::size_t index)
{
  return static_cast<abm::common::RandomStream>(index);
}

} // namespace

// каждый поток повторяет свою последовательность при одинаковом мастер-сиде.
TEST(Random, EachStreamIsReproducible)
{
  abm::common::RandomStreams first{42};
  abm::common::RandomStreams second{42};

  for(std::size_t index = 0; index < abm::common::RANDOM_STREAM_COUNT; ++index)
  {
    const abm::common::RandomStream stream = streamAt(index);
    EXPECT_EQ(uniformDraws(first[stream], 100), uniformDraws(second[stream], 100))
      << abm::common::streamName(stream);
  }
}

// потоки не влияют друг на друга: порядок обращений не меняет их последовательности.
TEST(Random, StreamsAreIndependent)
{
  abm::common::RandomStreams topologyFirst{7};
  abm::common::RandomStreams behaviourFirst{7};

  const std::vector<double> topology = uniformDraws(topologyFirst[abm::common::RandomStream::Topology], 64);
  const std::vector<double> behaviour = uniformDraws(topologyFirst[abm::common::RandomStream::Behaviour], 32);

  EXPECT_EQ(topology, uniformDraws(behaviourFirst[abm::common::RandomStream::Topology], 64));
  EXPECT_EQ(behaviour, uniformDraws(behaviourFirst[abm::common::RandomStream::Behaviour], 32));
}

// разные потоки одного мастер-сида дают разные последовательности.
TEST(Random, StreamsDiffer)
{
  abm::common::RandomStreams streams{42};

  EXPECT_NE(uniformDraws(streams[abm::common::RandomStream::Topology], 32),
            uniformDraws(streams[abm::common::RandomStream::StaticParameters], 32));
}

// явный сид заменяет выведенный только у своего потока.
TEST(Random, OverridesReplaceOnlyTheirStream)
{
  abm::common::StreamSeedOverrides overrides{};
  overrides[static_cast<std::size_t>(abm::common::RandomStream::Topology)] = 1001;

  abm::common::RandomStreams overridden{42, overrides};
  abm::common::RandomStreams derived{42};

  abm::common::Random explicitTopology{1001};

  EXPECT_EQ(explicitTopology.uniform(), overridden[abm::common::RandomStream::Topology].uniform());
  EXPECT_EQ(derived[abm::common::RandomStream::Behaviour].uniform(),
            overridden[abm::common::RandomStream::Behaviour].uniform());
}

// сиды потоков выводятся из мастер-сида стабильной функцией (контракт воспроизводимости).
TEST(Random, DerivesStableStreamSeeds)
{
  abm::common::RandomStreams streams{42};

  EXPECT_EQ(0x95e112cc293da983ull, streams[abm::common::RandomStream::Topology].seed());
  EXPECT_EQ(0x1f58b9771b4f0635ull, streams[abm::common::RandomStream::StaticParameters].seed());
  EXPECT_EQ(0xfde0272e9477c37eull, streams[abm::common::RandomStream::DynamicParameters].seed());
  EXPECT_EQ(0x30e93708c6020b58ull, streams[abm::common::RandomStream::Behaviour].seed());

  abm::common::RandomStreams other{1};
  EXPECT_NE(streams[abm::common::RandomStream::Topology].seed(),
            other[abm::common::RandomStream::Topology].seed());
}

// имена потоков читаются из конфига и печатаются обратно.
TEST(Random, NamesMapToStreams)
{
  for(std::size_t index = 0; index < abm::common::RANDOM_STREAM_COUNT; ++index)
  {
    const abm::common::RandomStream stream = streamAt(index);

    EXPECT_TRUE(abm::common::parseRandomStream(abm::common::streamName(stream)) == stream);
  }

  EXPECT_FALSE(abm::common::parseRandomStream("master_seed").has_value());
}

// повторный seedRandomStreams с тем же сидом начинает все потоки заново.
TEST(Random, ReseedingRestartsAllStreams)
{
  abm::core::registry world;

  abm::common::seedRandomStreams(world, 7);
  const std::vector<double> first =
    uniformDraws(abm::common::randomOf(world, abm::common::RandomStream::DynamicParameters), 32);

  abm::common::seedRandomStreams(world, 7);
  const std::vector<double> second =
    uniformDraws(abm::common::randomOf(world, abm::common::RandomStream::DynamicParameters), 32);

  EXPECT_EQ(first, second);
}

// bernoulli: нулевая вероятность не даёт успехов, единичная — даёт всегда.
TEST(Random, BernoulliRespectsProbabilityBounds)
{
  abm::common::Random never{7};
  abm::common::Random always{7};

  for(int index = 0; index < 100; ++index)
  {
    EXPECT_FALSE(never.bernoulli(0.0));
    EXPECT_TRUE(always.bernoulli(1.0));
  }
}

// bernoulli детерминирован при одинаковом сиде.
TEST(Random, BernoulliIsDeterministic)
{
  abm::common::Random first{11};
  abm::common::Random second{11};

  for(int index = 0; index < 100; ++index)
    EXPECT_EQ(first.bernoulli(0.5), second.bernoulli(0.5));
}
