#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Value.h"
#include "plan/SimulationPlan.h"
#include "systems/MetricsCollector.h"

namespace abm::io
{

/// Превратить значение метрики в строку CSV.
/// @param value Значение метрики.
/// @return Кратчайшее числовое представление без потери точности.
std::string formatMetric(const abm::core::Value& value);

/// Собрать заголовок таблицы метрик из плана.
/// @param plan План симуляции.
/// @return Колонка step и метрики в порядке плана.
std::vector<std::string> metricHeader(const abm::plan::SimulationPlan& plan);

/// Собрать строки таблицы метрик за все шаги прогона.
/// @param plan План симуляции.
/// @param collector Накопленные метрики.
/// @param steps Число шагов прогона.
/// @return Строки за все шаги, включая шаги без метрик.
std::vector<std::vector<std::string>> metricRows(const abm::plan::SimulationPlan& plan,
                                                 const abm::systems::MetricsCollector& collector,
                                                 std::int64_t steps);

} // namespace abm::io
