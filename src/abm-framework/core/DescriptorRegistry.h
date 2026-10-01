#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>

#include "core/Descriptors.h"

namespace abm::core
{

/// Единая точка входа к дескрипторам
class DescriptorRegistry
{
public:
  /// Зарегистрировать дескриптор модели под именем и отразить её компоненты в мета-систему
  /// @param name Имя модели из конфига.
  /// @param model Состав модели.
  void registerModelDescriptor(std::string name, ModelDescriptor model);

  /// Получить дескриптор модели по имени.
  /// @param name Имя модели из конфига.
  /// @return Дескриптор или nullptr, если модели с таким именем нет.
  const ModelDescriptor* getModelDescriptor(std::string_view name) const;

  /// Объявить агрегацию метрики.
  /// @param name Имя агрегации из конфига.
  void registerAggregation(std::string name); // TODO ABM_9 превратить в registerAggregationDescriptor по аналогии с registerModelDescriptor

  /// Есть ли агрегация с таким именем.
  /// @param name Имя агрегации из конфига.
  /// @return true, если агрегация зарегистрирована.
  bool containsAggregation(std::string_view name) const; // TODO ABM_9 превратить в getAggregationDescriptorпо аналогии с getModelDescriptor

private:
  std::map<std::string, ModelDescriptor> m_models; ///< Дескрипторы моделей по именам.
  std::set<std::string> m_aggregations;            ///< Известные агрегации. //TODO ABM_9 Дескрипторы агрегаций по именам.
}; // class DescriptorRegistry

/// Зарегистрировать агрегации вертикального среза: count, mean, sum.
/// @param registry Реестр, в который добавляются агрегации.
/// TODO (ABM_9) это явно тут только временно!
void registerBuiltinAggregations(DescriptorRegistry& registry);

} // namespace abm::core
