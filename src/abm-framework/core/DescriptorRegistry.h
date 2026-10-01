#pragma once

#include <map>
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

  /// Зарегистрировать дескриптор агрегации под именем.
  /// @param name Имя агрегации из конфига.
  /// @param descriptor Как считать метрику этой агрегацией.
  void registerAggregationDescriptor(std::string name, AggregationDescriptor descriptor);

  /// Получить дескриптор агрегации по имени.
  /// @param name Имя агрегации из конфига.
  /// @return Дескриптор или nullptr, если агрегации с таким именем нет.
  const AggregationDescriptor* getAggregationDescriptor(std::string_view name) const;

private:
  std::map<std::string, ModelDescriptor> m_models;             ///< Дескрипторы моделей по именам.
  std::map<std::string, AggregationDescriptor> m_aggregations; ///< Дескрипторы агрегаций по именам.
}; // class DescriptorRegistry

/// Зарегистрировать агрегации вертикального среза.
/// @param registry Реестр, в который добавляются агрегации.
void registerBuiltinAggregations(DescriptorRegistry& registry);

} // namespace abm::core
