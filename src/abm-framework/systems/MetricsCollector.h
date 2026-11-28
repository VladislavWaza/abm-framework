#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/Descriptors.h"

namespace abm::systems
{

/// Одна запись метрики на шаге.
struct MetricRecord
{
  std::int64_t step;            ///< Номер шага.
  std::string column;           ///< Имя колонки.
  abm::core::MetricValue value; ///< Значение метрики.
}; // struct MetricRecord

/// Накопитель метрик прогона.
class MetricsCollector
{
public:
  /// Записать значение метрики на шаге.
  /// @param step Номер шага.
  /// @param column Имя колонки.
  /// @param value Значение метрики.
  void record(const std::int64_t step, std::string column, abm::core::MetricValue value)
  {
    m_records.push_back(MetricRecord{step, std::move(column), std::move(value)});
  }

  /// Все записи в порядке поступления.
  /// @return Записи шагов и метрик.
  const std::vector<MetricRecord>& records() const
  {
    return m_records;
  }

private:
  std::vector<MetricRecord> m_records; ///< Записи в порядке поступления.
}; // class MetricsCollector

} // namespace abm::systems
