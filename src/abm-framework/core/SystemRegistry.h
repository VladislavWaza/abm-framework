#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "core/System.h"

namespace abm::core
{

/// Имя системы → фабрика.
class SystemRegistry
{
public:
  /// Зарегистрировать фабрику системы под именем.
  /// @param name Имя системы из конфига.
  template<typename S>
  void registerSystem(std::string name)
  {
    m_factories.insert_or_assign(std::move(name), [] { return std::make_unique<S>(); });
  }

  /// Создать систему по имени.
  /// @param name Имя системы из конфига.
  /// @return Система или nullptr, если системы с таким именем нет.
  std::unique_ptr<System> create(std::string_view name) const;

private:
  std::map<std::string, std::function<std::unique_ptr<System>()>> m_factories; ///< Фабрики по именам.
}; // class SystemRegistry

} // namespace abm::core
