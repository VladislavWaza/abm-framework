#pragma once

#include <map>
#include <string>
#include <string_view>

#include "plan/Descriptors.h"

namespace abm::plan
{

/// Имя модели → её дескриптор.
class DescriptorRegistry // TODO ABM_6
{
public:
  /// Зарегистрировать дескриптор модели под именем.
  /// @param name Имя модели из конфига.
  /// @param descriptor Состав модели.
  void registerDescriptor(std::string name, ModelDescriptor descriptor);

  /// Найти дескриптор модели по имени.
  /// @param name Имя модели из конфига.
  /// @return Дескриптор или nullptr, если модели с таким именем нет.
  const ModelDescriptor* get(std::string_view name) const;

private:
  std::map<std::string, ModelDescriptor> m_descriptors; ///< Дескрипторы по именам.
}; // class DescriptorRegistry

} // namespace abm::plan
