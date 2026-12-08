#include "common/Random.h"

#include <cassert>
#include <utility>

namespace abm::common
{

namespace
{

/// Константы FNV-1a для 64 бит.
constexpr std::uint64_t FNV_OFFSET_BASIS = 14695981039346656037ull;
constexpr std::uint64_t FNV_PRIME = 1099511628211ull;

/// Хеш имени потока: FNV-1a по байтам.
/// @param name Имя потока.
/// @return 64-битный хеш.
std::uint64_t nameHash(const std::string_view name)
{
  std::uint64_t hash = FNV_OFFSET_BASIS;

  for(const char symbol : name)
  {
    hash ^= static_cast<std::uint64_t>(static_cast<unsigned char>(symbol));
    hash *= FNV_PRIME;
  }

  return hash;
}

/// Перемешать число финализатором SplitMix64.
/// @param value Исходное число.
/// @return Перемешанное число.
std::uint64_t mix(std::uint64_t value)
{
  value += 0x9e3779b97f4a7c15ull;
  value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ull;
  value = (value ^ (value >> 27)) * 0x94d049bb133111ebull;

  return value ^ (value >> 31);
}

/// Создать потоки по порядку перечисления.
template<std::size_t... Index>
std::array<Random, RANDOM_STREAM_COUNT> makeStreams(const std::uint64_t seed, const StreamSeedOverrides& overrides,
                                                    std::index_sequence<Index...>)
{
  return {Random{overrides[Index] ? *overrides[Index] : deriveSeed(seed, static_cast<RandomStream>(Index))}...};
}

} // namespace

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

std::string_view streamName(const RandomStream stream)
{
  switch(stream)
  {
    case RandomStream::Topology:
      return "topology";
    case RandomStream::StaticParameters:
      return "static_parameters";
    case RandomStream::DynamicParameters:
      return "dynamic_parameters";
    case RandomStream::Behaviour:
      return "behaviour";
  }

  assert(false);
  return {};
}

std::optional<RandomStream> parseRandomStream(const std::string_view name)
{
  for(std::size_t index = 0; index < RANDOM_STREAM_COUNT; ++index)
  {
    const auto stream = static_cast<RandomStream>(index);

    if(streamName(stream) == name)
      return stream;
  }

  return std::nullopt;
}

std::uint64_t deriveSeed(const std::uint64_t seed, const RandomStream stream)
{
  return mix(nameHash(streamName(stream)) ^ seed);
}

RandomStreams::RandomStreams(const std::uint64_t seed, const StreamSeedOverrides& overrides)
  : m_seed{seed}
  , m_streams(makeStreams(seed, overrides, std::make_index_sequence<RANDOM_STREAM_COUNT>{}))
{
}

Random& RandomStreams::operator[](const RandomStream stream)
{
  const auto index = static_cast<std::size_t>(stream);
  assert(index < RANDOM_STREAM_COUNT);

  return m_streams[index];
}

const Random& RandomStreams::operator[](const RandomStream stream) const
{
  const auto index = static_cast<std::size_t>(stream);
  assert(index < RANDOM_STREAM_COUNT);

  return m_streams[index];
}

std::uint64_t RandomStreams::seed() const
{
  return m_seed;
}

RandomStreams& seedRandomStreams(abm::core::registry& reg, const std::uint64_t seed,
                                 const StreamSeedOverrides& overrides)
{
  return reg.ctx().insert_or_assign(RandomStreams{seed, overrides});
}

RandomStreams& randomStreamsOf(abm::core::registry& reg)
{
  return reg.ctx().get<RandomStreams>();
}

const RandomStreams& randomStreamsOf(const abm::core::registry& reg)
{
  return reg.ctx().get<RandomStreams>();
}

Random& randomOf(abm::core::registry& reg, const RandomStream stream)
{
  return randomStreamsOf(reg)[stream];
}

} // namespace abm::common
