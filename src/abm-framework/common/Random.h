#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string_view>

#include "core/entity.h"

namespace abm::common
{

/// Детерминированный источник случайных чисел прогона.
class Random
{
public:
  /// Создать источник с сидом прогона.
  /// @param seed Сид; одинаковый сид даёт одинаковую последовательность.
  explicit Random(std::uint64_t seed);

  /// Получить равномерное число в [0, 1).
  /// @return Значение из полуинтервала [0, 1).
  [[nodiscard]] double uniform();

  /// Получить исход с вероятностью true, равной probability.
  /// @param probability Вероятность true; должна быть в [0, 1].
  /// @return true, если исход наступил.
  [[nodiscard]] bool bernoulli(double probability);

  /// Сид, с которым создан источник.
  /// @return Сид прогона.
  [[nodiscard]] std::uint64_t seed() const;

private:
  std::uint64_t m_seed;     ///< Сид прогона.
  std::mt19937_64 m_engine; ///< Детерминированный генератор.
}; // class Random

/// Назначение случайности прогона: независимый поток.
enum class RandomStream
{
  Topology,          ///< Структура сети при построении.
  StaticParameters,  ///< Значения агентов при создании.
  DynamicParameters, ///< Значения динамических параметров на шаге.
  Behaviour          ///< Исходы систем модели на шаге.
}; // enum class RandomStream

/// Число потоков.
/// @note Последний элемент перечисления — маркер размера: значения идут подряд.
inline constexpr std::size_t RANDOM_STREAM_COUNT = static_cast<std::size_t>(RandomStream::Behaviour) + 1;

/// Имя потока для конфига и диагностики.
/// @param stream Поток.
/// @return Имя потока строчными буквами.
[[nodiscard]] std::string_view streamName(RandomStream stream);

/// Поток по имени из конфига.
/// @param name Имя потока.
/// @return Поток или nullopt для неизвестного имени.
[[nodiscard]] std::optional<RandomStream> parseRandomStream(std::string_view name);

/// Сид потока, выведенный из мастер-сида.
/// @param seed Мастер-сид прогона.
/// @param stream Поток.
/// @return Сид потока.
/// @note Стабильная функция: зависит только от имени потока и мастер-сида, не от
/// платформы, версии стандартной библиотеки и порядка объявления потоков.
[[nodiscard]] std::uint64_t deriveSeed(std::uint64_t seed, RandomStream stream);

/// Переопределения сидов по потокам; пустое значение — вывести из мастер-сида.
using StreamSeedOverrides = std::array<std::optional<std::uint64_t>, RANDOM_STREAM_COUNT>;

/// Набор независимых потоков случайности прогона.
class RandomStreams
{
public:
  /// Создать потоки: переопределённые берут свой сид, остальные — выведенный из мастер-сида.
  /// @param seed Мастер-сид прогона.
  /// @param overrides Сиды отдельных потоков; пустые элементы означают вывод из мастер-сида.
  explicit RandomStreams(std::uint64_t seed, const StreamSeedOverrides& overrides = {});

  /// Поток по назначению.
  /// @param stream Поток.
  /// @return Источник случайных чисел потока.
  Random& operator[](RandomStream stream);

  /// Поток по назначению.
  /// @param stream Поток.
  /// @return Источник случайных чисел потока.
  const Random& operator[](RandomStream stream) const;

  /// Мастер-сид прогона.
  /// @return Сид, из которого выведены потоки.
  [[nodiscard]] std::uint64_t seed() const;

private:
  std::uint64_t m_seed;                              ///< Мастер-сид прогона.
  std::array<Random, RANDOM_STREAM_COUNT> m_streams; ///< Потоки в порядке RandomStream.
}; // class RandomStreams

/// Поместить потоки случайности в контекст реестра.
/// @param reg Реестр симуляции.
/// @param seed Мастер-сид прогона.
/// @param overrides Сиды отдельных потоков.
/// @return Набор потоков, хранящийся в контексте.
RandomStreams& seedRandomStreams(abm::core::registry& reg, std::uint64_t seed,
                                 const StreamSeedOverrides& overrides = {});

/// Получить набор потоков случайности из контекста.
/// @param reg Реестр симуляции.
/// @return Набор потоков из контекста.
RandomStreams& randomStreamsOf(abm::core::registry& reg);

/// Получить набор потоков случайности из контекста.
/// @copydetails randomStreamsOf
const RandomStreams& randomStreamsOf(const abm::core::registry& reg);

/// Получить поток случайности по назначению.
/// @param reg Реестр симуляции.
/// @param stream Поток.
/// @return Источник случайных чисел потока.
Random& randomOf(abm::core::registry& reg, RandomStream stream);

} // namespace abm::common
