#pragma once

#include <cstdint>
#include <random>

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

/// Поместить источник случайных чисел в контекст реестра с сидом прогона.
/// @param reg Реестр симуляции.
/// @param seed Сид прогона.
/// @return Источник, хранящийся в контексте.
Random& seedRandom(abm::core::registry& reg, std::uint64_t seed);

/// Получить источник случайных чисел прогона из контекста.
/// @param reg Реестр симуляции.
/// @return Источник из контекста.
Random& randomOf(abm::core::registry& reg);

/// Получить источник случайных чисел прогона из контекста.
/// @copydetails randomOf
const Random& randomOf(const abm::core::registry& reg);

} // namespace abm::common
