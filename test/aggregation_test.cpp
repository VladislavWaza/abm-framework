#include <cstdint>
#include <memory>
#include <string_view>
#include <variant>

#include <gtest/gtest.h>

#include <entt/entt.hpp>

#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"

namespace
{

/// @brief Агрегации среза: математика по значениям поля.
class AggregationTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    abm::core::registerBuiltinAggregations(m_descriptors);
  }

  /// Дескриптор встроенной агрегации по имени.
  const abm::core::AggregationDescriptor* descriptor(const std::string_view name)
  {
    return m_descriptors.getAggregationDescriptor(name);
  }

  abm::core::DescriptorRegistry m_descriptors;
}; // class AggregationTest

/// Значение метрики целого вида.
std::int64_t asInteger(const abm::core::MetricValue& value)
{
  return std::get<std::int64_t>(value);
}

/// Значение метрики дробного вида.
double asReal(const abm::core::MetricValue& value)
{
  return std::get<double>(value);
}

} // namespace

/// @brief count считает истинные значения.
TEST_F(AggregationTest, CountsTruthyValues)
{
  const abm::core::AggregationDescriptor* count = descriptor("count");
  ASSERT_NE(nullptr, count);

  const std::unique_ptr<abm::core::Aggregation> aggregation = count->create(entt::resolve<bool>());

  for(const bool value : {true, false, true, true})
    aggregation->add(entt::meta_any{value});

  EXPECT_EQ(std::int64_t{3}, asInteger(aggregation->result()));
}

/// @brief sum целого поля сохраняет точность больших значений.
TEST_F(AggregationTest, SumsIntegersWithoutPrecisionLoss)
{
  const abm::core::AggregationDescriptor* sum = descriptor("sum");
  ASSERT_NE(nullptr, sum);

  const std::unique_ptr<abm::core::Aggregation> aggregation = sum->create(entt::resolve<std::int64_t>());

  aggregation->add(entt::meta_any{std::int64_t{9007199254740993}}); // 2^53 + 1
  aggregation->add(entt::meta_any{std::int64_t{1}});

  EXPECT_EQ(std::int64_t{9007199254740994}, asInteger(aggregation->result()));
}

/// @brief sum дробного поля возвращает дробное.
TEST_F(AggregationTest, SumsRealsAsReal)
{
  const abm::core::AggregationDescriptor* sum = descriptor("sum");
  ASSERT_NE(nullptr, sum);

  const std::unique_ptr<abm::core::Aggregation> aggregation = sum->create(entt::resolve<double>());

  aggregation->add(entt::meta_any{0.5});
  aggregation->add(entt::meta_any{0.25});

  EXPECT_DOUBLE_EQ(0.75, asReal(aggregation->result()));
}

/// @brief mean по логическому полю — доля истинных.
TEST_F(AggregationTest, MeansBooleansAsFraction)
{
  const abm::core::AggregationDescriptor* mean = descriptor("mean");
  ASSERT_NE(nullptr, mean);

  const std::unique_ptr<abm::core::Aggregation> aggregation = mean->create(entt::resolve<bool>());

  for(const bool value : {true, true, false, false})
    aggregation->add(entt::meta_any{value});

  EXPECT_DOUBLE_EQ(0.5, asReal(aggregation->result()));
}

/// @brief min и max отдают крайние значения в типе поля.
TEST_F(AggregationTest, FindsExtremes)
{
  const abm::core::AggregationDescriptor* min = descriptor("min");
  const abm::core::AggregationDescriptor* max = descriptor("max");
  ASSERT_NE(nullptr, min);
  ASSERT_NE(nullptr, max);

  const std::unique_ptr<abm::core::Aggregation> minimum = min->create(entt::resolve<std::int64_t>());
  const std::unique_ptr<abm::core::Aggregation> maximum = max->create(entt::resolve<std::int64_t>());

  for(const std::int64_t value : {3, 1, 2})
  {
    minimum->add(entt::meta_any{value});
    maximum->add(entt::meta_any{value});
  }

  EXPECT_EQ(std::int64_t{1}, asInteger(minimum->result()));
  EXPECT_EQ(std::int64_t{3}, asInteger(maximum->result()));
}

/// @brief median: нечётное число — центральное значение, чётное — среднее двух центральных; результат — дробное.
TEST_F(AggregationTest, TakesMedian)
{
  const abm::core::AggregationDescriptor* median = descriptor("median");
  ASSERT_NE(nullptr, median);

  const std::unique_ptr<abm::core::Aggregation> odd = median->create(entt::resolve<double>());
  const std::unique_ptr<abm::core::Aggregation> even = median->create(entt::resolve<double>());

  for(const std::int64_t value : {3, 1, 2})
    odd->add(entt::meta_any{value});

  for(const double value : {1.0, 2.0, 3.0, 4.0})
    even->add(entt::meta_any{value});

  EXPECT_DOUBLE_EQ(2.0, asReal(odd->result()));
  EXPECT_DOUBLE_EQ(2.5, asReal(even->result()));
}

/// @brief count по числовому полю считает ненулевые значения.
TEST_F(AggregationTest, CountsNonZeroNumbers)
{
  const abm::core::AggregationDescriptor* count = descriptor("count");
  ASSERT_NE(nullptr, count);

  const std::unique_ptr<abm::core::Aggregation> aggregation = count->create(entt::resolve<std::int64_t>());

  for(const std::int64_t value : {0, 2, 0, -5})
    aggregation->add(entt::meta_any{value});

  EXPECT_EQ(std::int64_t{2}, asInteger(aggregation->result()));
}

/// @brief sum по логическому полю считает истинные значения.
TEST_F(AggregationTest, SumsBooleansAsIntegers)
{
  const abm::core::AggregationDescriptor* sum = descriptor("sum");
  ASSERT_NE(nullptr, sum);

  const std::unique_ptr<abm::core::Aggregation> aggregation = sum->create(entt::resolve<bool>());

  for(const bool value : {true, false, true})
    aggregation->add(entt::meta_any{value});

  EXPECT_EQ(std::int64_t{2}, asInteger(aggregation->result()));
}

/// @brief variance и stddev считаются по генеральной совокупности.
TEST_F(AggregationTest, ComputesVarianceAndStandardDeviation)
{
  const abm::core::AggregationDescriptor* variance = descriptor("variance");
  const abm::core::AggregationDescriptor* stddev = descriptor("stddev");
  ASSERT_NE(nullptr, variance);
  ASSERT_NE(nullptr, stddev);

  const std::unique_ptr<abm::core::Aggregation> spread = variance->create(entt::resolve<double>());
  const std::unique_ptr<abm::core::Aggregation> deviation = stddev->create(entt::resolve<double>());

  for(const double value : {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0})
  {
    spread->add(entt::meta_any{value});
    deviation->add(entt::meta_any{value});
  }

  EXPECT_NEAR(4.0, asReal(spread->result()), 1e-9);
  EXPECT_NEAR(2.0, asReal(deviation->result()), 1e-9);
}

/// @brief Дисперсия и отклонение одного значения равны нулю.
TEST_F(AggregationTest, ComputesVarianceOfSingleValue)
{
  const abm::core::AggregationDescriptor* variance = descriptor("variance");
  const abm::core::AggregationDescriptor* stddev = descriptor("stddev");
  ASSERT_NE(nullptr, variance);
  ASSERT_NE(nullptr, stddev);

  const std::unique_ptr<abm::core::Aggregation> spread = variance->create(entt::resolve<double>());
  const std::unique_ptr<abm::core::Aggregation> deviation = stddev->create(entt::resolve<double>());

  spread->add(entt::meta_any{7.5});
  deviation->add(entt::meta_any{7.5});

  EXPECT_DOUBLE_EQ(0.0, asReal(spread->result()));
  EXPECT_DOUBLE_EQ(0.0, asReal(deviation->result()));
}

/// @brief Дисперсия не теряет точность при больших значениях с малой дисперсией.
TEST_F(AggregationTest, KeepsVariancePrecisionForLargeValues)
{
  const abm::core::AggregationDescriptor* variance = descriptor("variance");
  ASSERT_NE(nullptr, variance);

  const std::unique_ptr<abm::core::Aggregation> spread = variance->create(entt::resolve<double>());

  for(const double value : {1e9 + 1.0, 1e9 + 2.0, 1e9 + 3.0})
      spread->add(entt::meta_any{value});

  EXPECT_NEAR(2.0 / 3.0, asReal(spread->result()), 1e-9);
}

/// @brief reset начинает шаг заново.
TEST_F(AggregationTest, ResetsBetweenSteps)
{
  const abm::core::AggregationDescriptor* sum = descriptor("sum");
  ASSERT_NE(nullptr, sum);

  const std::unique_ptr<abm::core::Aggregation> aggregation = sum->create(entt::resolve<std::int64_t>());

  aggregation->add(entt::meta_any{std::int64_t{5}});
  EXPECT_EQ(std::int64_t{5}, asInteger(aggregation->result()));

  aggregation->reset();
  aggregation->add(entt::meta_any{std::int64_t{2}});

  EXPECT_EQ(std::int64_t{2}, asInteger(aggregation->result()));
}
