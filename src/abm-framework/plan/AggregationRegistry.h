#pragma once

#include <set>
#include <string>
#include <string_view>

namespace abm::plan
{

/// Известные плану агрегации метрик.
class AggregationRegistry
{
public:
  /// Объявить агрегацию.
  /// @param name Имя агрегации из конфига.
  void registerAggregation(std::string name);

  /// Знать ли агрегацию с таким именем.
  /// @param name Имя агрегации из конфига.
  /// @return true, если агрегация зарегистрирована.
  bool contains(std::string_view name) const;

private:
  std::set<std::string> m_aggregations; ///< Известные агрегации.
}; // class AggregationRegistry

/// Зарегистрировать агрегации вертикального среза: count, share, sum.
/// @param registry Реестр, в который добавляются агрегации.
void registerBuiltinAggregations(AggregationRegistry& registry);

} // namespace abm::plan
