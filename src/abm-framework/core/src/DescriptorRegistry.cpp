#include "core/DescriptorRegistry.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace abm::core
{

namespace
{

/// Значение поля как число нужного типа.
template<typename T>
T valueAs(const entt::meta_any& value)
{
  return value.cast<T>();
}

/// Сколько значений истинны.
class CountAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_count = 0;
  }

  void add(const entt::meta_any& value) override
  {
    if(value.cast<bool>())
      ++m_count;
  }

  MetricValue result() const override
  {
    return m_count;
  }

private:
  std::int64_t m_count{}; ///< Накопленное число истинных значений.
}; // class CountAggregation

/// Сумма значений; тип результата — тип поля.
template<typename T>
class SumAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_sum = T{};
  }

  void add(const entt::meta_any& value) override
  {
    m_sum += valueAs<T>(value);
  }

  MetricValue result() const override
  {
    return m_sum;
  }

private:
  T m_sum{}; ///< Накопленная сумма.
}; // class SumAggregation

/// Наименьшее значение; тип результата — тип поля.
template<typename T>
class MinAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_value.reset();
  }

  void add(const entt::meta_any& value) override
  {
    const T next = valueAs<T>(value);
    m_value = m_value ? std::min(*m_value, next) : next;
  }

  MetricValue result() const override
  {
    return m_value.value_or(T{});
  }

private:
  std::optional<T> m_value; ///< Наименьшее из увиденных.
}; // class MinAggregation

/// Наибольшее значение; тип результата — тип поля.
template<typename T>
class MaxAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_value.reset();
  }

  void add(const entt::meta_any& value) override
  {
    const T next = valueAs<T>(value);
    m_value = m_value ? std::max(*m_value, next) : next;
  }

  MetricValue result() const override
  {
    return m_value.value_or(T{});
  }

private:
  std::optional<T> m_value; ///< Наибольшее из увиденных.
}; // class MaxAggregation

/// Среднее значение; результат — дробное.
class MeanAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_sum = 0.0;
    m_count = 0;
  }

  void add(const entt::meta_any& value) override
  {
    m_sum += value.cast<double>();
    ++m_count;
  }

  MetricValue result() const override
  {
    return m_count ? m_sum / static_cast<double>(m_count) : 0.0;
  }

private:
  double m_sum{};         ///< Накопленная сумма.
  std::int64_t m_count{}; ///< Сколько значений учтено.
}; // class MeanAggregation

/// Медиана; для чётного числа значений — среднее двух центральных.
template<typename T>
class MedianAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_values.clear();
  }

  void add(const entt::meta_any& value) override
  {
    m_values.push_back(valueAs<T>(value));
  }

  MetricValue result() const override
  {
    if(m_values.empty())
      return T{};

    std::vector<T> sorted = m_values;
    std::sort(sorted.begin(), sorted.end());

    const std::size_t middle = sorted.size() / 2;

    if(sorted.size() % 2u != 0u)
      return sorted[middle];

    return static_cast<T>((static_cast<double>(sorted[middle - 1]) + static_cast<double>(sorted[middle])) / 2.0);
  }

private:
  std::vector<T> m_values; ///< Все значения шага.
}; // class MedianAggregation

/// Среднее и разброс по Уэлфорду; делим на n (генеральная совокупность).
class RunningMoments
{
public:
  void reset()
  {
    m_count = 0;
    m_mean = 0.0;
    m_m2 = 0.0;
  }

  void add(const double value)
  {
    ++m_count;

    const double delta = value - m_mean;
    m_mean += delta / static_cast<double>(m_count);
    m_m2 += delta * (value - m_mean);
  }

  double variance() const
  {
    return m_count ? m_m2 / static_cast<double>(m_count) : 0.0;
  }

private:
  std::int64_t m_count{}; ///< Сколько значений учтено.
  double m_mean{};        ///< Текущее среднее.
  double m_m2{};          ///< Сумма квадратов отклонений.
}; // class RunningMoments

/// Дисперсия значений; результат — дробное.
class VarianceAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_moments.reset();
  }

  void add(const entt::meta_any& value) override
  {
    m_moments.add(value.cast<double>());
  }

  MetricValue result() const override
  {
    return m_moments.variance();
  }

private:
  RunningMoments m_moments; ///< Накопитель моментов.
}; // class VarianceAggregation

/// Стандартное отклонение значений; результат — дробное.
class StddevAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_moments.reset();
  }

  void add(const entt::meta_any& value) override
  {
    m_moments.add(value.cast<double>());
  }

  MetricValue result() const override
  {
    return std::sqrt(m_moments.variance());
  }

private:
  RunningMoments m_moments; ///< Накопитель моментов.
}; // class StddevAggregation

/// Дескриптор агрегации, не зависящей от типа поля.
template<typename Accumulator>
AggregationDescriptor aggregationDescriptor()
{
  return AggregationDescriptor{
    .create = [](const entt::meta_type&) -> std::unique_ptr<Aggregation> { return std::make_unique<Accumulator>(); }};
}

/// Дескриптор числовой агрегации: для целого поля — накопитель int64, иначе double.
template<template<typename> class Accumulator>
AggregationDescriptor numericAggregationDescriptor()
{
  return AggregationDescriptor{
    .create = [](const entt::meta_type& fieldType) -> std::unique_ptr<Aggregation>
    {
      if(fieldType.is_integral())
        return std::make_unique<Accumulator<std::int64_t>>();

      return std::make_unique<Accumulator<double>>();
    }};
}

} // namespace

void DescriptorRegistry::registerModelDescriptor(std::string name, ModelDescriptor model)
{
  for(const ComponentDescriptor& component : model.components)
    component.reflect();

  m_models.insert_or_assign(std::move(name), std::move(model));
}

const ModelDescriptor* DescriptorRegistry::getModelDescriptor(const std::string_view name) const
{
  const auto found = m_models.find(std::string{name});

  return found == m_models.end() ? nullptr : &found->second;
}

void DescriptorRegistry::registerAggregationDescriptor(std::string name, AggregationDescriptor descriptor)
{
  m_aggregations.insert_or_assign(std::move(name), std::move(descriptor));
}

const AggregationDescriptor* DescriptorRegistry::getAggregationDescriptor(const std::string_view name) const
{
  const auto found = m_aggregations.find(std::string{name});

  return found == m_aggregations.end() ? nullptr : &found->second;
}

void registerBuiltinAggregations(DescriptorRegistry& registry)
{
  registry.registerAggregationDescriptor("count", aggregationDescriptor<CountAggregation>());
  registry.registerAggregationDescriptor("sum", numericAggregationDescriptor<SumAggregation>());
  registry.registerAggregationDescriptor("mean", aggregationDescriptor<MeanAggregation>());
  registry.registerAggregationDescriptor("min", numericAggregationDescriptor<MinAggregation>());
  registry.registerAggregationDescriptor("max", numericAggregationDescriptor<MaxAggregation>());
  registry.registerAggregationDescriptor("median", numericAggregationDescriptor<MedianAggregation>());
  registry.registerAggregationDescriptor("variance", aggregationDescriptor<VarianceAggregation>());
  registry.registerAggregationDescriptor("stddev", aggregationDescriptor<StddevAggregation>());
}

} // namespace abm::core
