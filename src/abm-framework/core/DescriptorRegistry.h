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

  /// Зарегистрировать функцию выражения под именем.
  /// @param name Имя функции в выражении.
  /// @param descriptor Как вычислять функцию.
  void registerFunctionDescriptor(std::string name, FunctionDescriptor descriptor);

  /// Получить функцию выражения по имени.
  /// @param name Имя функции в выражении.
  /// @return Дескриптор или nullptr, если функции с таким именем нет.
  const FunctionDescriptor* getFunctionDescriptor(std::string_view name) const;

  /// Зарегистрировать распределение выражения под именем.
  /// @param name Имя распределения в выражении.
  /// @param descriptor Как получать выборку.
  void registerDistributionDescriptor(std::string name, DistributionDescriptor descriptor);

  /// Получить распределение выражения по имени.
  /// @param name Имя распределения в выражении.
  /// @return Дескриптор или nullptr, если распределения с таким именем нет.
  const DistributionDescriptor* getDistributionDescriptor(std::string_view name) const;

private:
  std::map<std::string, ModelDescriptor> m_models;               ///< Дескрипторы моделей по именам.
  std::map<std::string, AggregationDescriptor> m_aggregations;   ///< Дескрипторы агрегаций по именам.
  std::map<std::string, FunctionDescriptor> m_functions;         ///< Дескрипторы функций по именам.
  std::map<std::string, DistributionDescriptor> m_distributions; ///< Дескрипторы распределений по именам.
}; // class DescriptorRegistry

/// Зарегистрировать агрегации вертикального среза.
/// @param registry Реестр, в который добавляются агрегации.
void registerBuiltinAggregations(DescriptorRegistry& registry);

} // namespace abm::core
