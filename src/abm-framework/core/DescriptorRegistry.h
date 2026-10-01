#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>

#include "core/Descriptors.h"

namespace abm::core
{

/// Единая точка входа к дескрипторам: модели и агрегации.
class DescriptorRegistry
{
public:
  /// Зарегистрировать дескриптор модели под именем и отразить её компоненты.
  /// @param name Имя модели из конфига.
  /// @param model Состав модели.
  void registerDescriptor(std::string name, ModelDescriptor model);

  /// Найти дескриптор модели по имени.
  /// @param name Имя модели из конфига.
  /// @return Дескриптор или nullptr, если модели с таким именем нет.
  const ModelDescriptor* get(std::string_view name) const;

  /// Объявить агрегацию метрики.
  /// @param name Имя агрегации из конфига.
  void registerAggregation(std::string name);

  /// Есть ли агрегация с таким именем.
  /// @param name Имя агрегации из конфига.
  /// @return true, если агрегация зарегистрирована.
  bool containsAggregation(std::string_view name) const;

private:
  std::map<std::string, ModelDescriptor> m_models; ///< Дескрипторы моделей по именам.
  std::set<std::string> m_aggregations;            ///< Известные агрегации.
}; // class DescriptorRegistry

/// Зарегистрировать агрегации вертикального среза: count, mean, sum.
/// @param registry Реестр, в который добавляются агрегации.
/// TODO (ABM_9) это явно тут только временно!
void registerBuiltinAggregations(DescriptorRegistry& registry);

} // namespace abm::core
