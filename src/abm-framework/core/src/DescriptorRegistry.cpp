#include "core/DescriptorRegistry.h"

#include <algorithm>
#include <cassert>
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

/// Сколько значений истинны.
class CountAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_count = 0;
  }

  void add(const Value& value) override
  {
    if(toBoolean(value))
      ++m_count;
  }

  Value result() const override
  {
    return m_count;
  }

private:
  std::int64_t m_count{}; ///< Накопленное число истинных значений.
}; // class CountAggregation

/// Операция «сложить» для свёртки значений.
struct Add
{
  template<typename T>
  T operator()(const T left, const T right) const
  {
    return left + right;
  }
};

/// Операция «меньшее из двух» для свёртки значений.
struct Min
{
  template<typename T>
  T operator()(const T left, const T right) const
  {
    return std::min(left, right);
  }
};

/// Операция «большее из двух» для свёртки значений.
struct Max
{
  template<typename T>
  T operator()(const T left, const T right) const
  {
    return std::max(left, right);
  }
};

/// Свёртка значений поля его операцией; результат — в типе поля.
template<typename T, typename Op>
class ReduceAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_value.reset();
  }

  void add(const Value& value) override
  {
    const T next = toArithmetic<T>(value);
    m_value = m_value ? Op{}(*m_value, next) : next;
  }

  Value result() const override
  {
    return m_value.value_or(T{});
  }

private:
  std::optional<T> m_value; ///< Накопленный результат свёртки.
}; // class ReduceAggregation

/// Сумма значений поля.
template<typename T>
using SumAggregation = ReduceAggregation<T, Add>;

/// Наименьшее значение поля.
template<typename T>
using MinAggregation = ReduceAggregation<T, Min>;

/// Наибольшее значение поля.
template<typename T>
using MaxAggregation = ReduceAggregation<T, Max>;

/// Среднее значение; результат — дробное.
class MeanAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_sum = 0.0;
    m_count = 0;
  }

  void add(const Value& value) override
  {
    m_sum += toReal(value);
    ++m_count;
  }

  Value result() const override
  {
    return m_count ? m_sum / static_cast<double>(m_count) : 0.0;
  }

private:
  double m_sum{};         ///< Накопленная сумма.
  std::int64_t m_count{}; ///< Сколько значений учтено.
}; // class MeanAggregation

/// Медиана: при чётном числе значений — среднее двух центральных; результат — дробное.
class MedianAggregation final : public Aggregation
{
public:
  void reset() override
  {
    m_values.clear();
  }

  void add(const Value& value) override
  {
    m_values.push_back(toReal(value));
  }

  Value result() const override
  {
    if(m_values.empty())
      return 0.0;

    std::vector<double> sorted = m_values;
    std::sort(sorted.begin(), sorted.end());

    const std::size_t middle = sorted.size() / 2;

    if(sorted.size() % 2u != 0u)
      return sorted[middle];

    return (sorted[middle - 1] + sorted[middle]) / 2.0;
  }

private:
  std::vector<double> m_values; ///< Все значения шага.
}; // class MedianAggregation

/// Среднее и разброс по Уэлфорду; делим на n (генеральная совокупность).
/// Для накопления среднего и дисперсии без хранения значений: обновляется по одному значению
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

/// Общее для дисперсии и её корня: накопление моментов по значению поля.
class SpreadAggregation : public Aggregation
{
public:
  void reset() override
  {
    m_moments.reset();
  }

  void add(const Value& value) override
  {
    m_moments.add(toReal(value));
  }

protected:
  /// Дисперсия накопленного.
  double variance() const
  {
    return m_moments.variance();
  }

private:
  RunningMoments m_moments; ///< Накопитель моментов.
}; // class SpreadAggregation

/// Дисперсия значений; результат — дробное.
class VarianceAggregation final : public SpreadAggregation
{
public:
  Value result() const override
  {
    return variance();
  }
}; // class VarianceAggregation

/// Стандартное отклонение значений; результат — дробное.
class StddevAggregation final : public SpreadAggregation
{
public:
  Value result() const override
  {
    return std::sqrt(variance());
  }
}; // class StddevAggregation

/// Дескриптор агрегации, не зависящей от типа поля.
template<typename Accumulator>
AggregationDescriptor makeAggregationDescriptor()
{
  return AggregationDescriptor{
    .create = [](const entt::meta_type&) -> std::unique_ptr<Aggregation> { return std::make_unique<Accumulator>(); }};
}

/// Дескриптор агрегации, зависящей от типа поля: целому полю — накопитель int64, дробному — double.
template<template<typename> class Accumulator>
AggregationDescriptor makeFieldTypedAggregationDescriptor()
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

void DescriptorRegistry::registerFunctionDescriptor(std::string name, FunctionDescriptor descriptor)
{
  assert(m_distributions.find(name) == m_distributions.end());
  m_functions.insert_or_assign(std::move(name), std::move(descriptor));
}

const FunctionDescriptor* DescriptorRegistry::getFunctionDescriptor(const std::string_view name) const
{
  const auto found = m_functions.find(std::string{name});

  return found == m_functions.end() ? nullptr : &found->second;
}

void DescriptorRegistry::registerDistributionDescriptor(std::string name, DistributionDescriptor descriptor)
{
  assert(m_functions.find(name) == m_functions.end());
  m_distributions.insert_or_assign(std::move(name), std::move(descriptor));
}

const DistributionDescriptor* DescriptorRegistry::getDistributionDescriptor(const std::string_view name) const
{
  const auto found = m_distributions.find(std::string{name});

  return found == m_distributions.end() ? nullptr : &found->second;
}

void registerBuiltinAggregations(DescriptorRegistry& registry)
{
  registry.registerAggregationDescriptor("count", makeAggregationDescriptor<CountAggregation>());
  registry.registerAggregationDescriptor("sum", makeFieldTypedAggregationDescriptor<SumAggregation>());
  registry.registerAggregationDescriptor("mean", makeAggregationDescriptor<MeanAggregation>());
  registry.registerAggregationDescriptor("min", makeFieldTypedAggregationDescriptor<MinAggregation>());
  registry.registerAggregationDescriptor("max", makeFieldTypedAggregationDescriptor<MaxAggregation>());
  registry.registerAggregationDescriptor("median", makeAggregationDescriptor<MedianAggregation>());
  registry.registerAggregationDescriptor("variance", makeAggregationDescriptor<VarianceAggregation>());
  registry.registerAggregationDescriptor("stddev", makeAggregationDescriptor<StddevAggregation>());
}

} // namespace abm::core
