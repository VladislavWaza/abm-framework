#pragma once

#include "core/DescriptorRegistry.h"

namespace abm::expr
{

/// Зарегистрировать встроенные функции и распределения выражений.
/// @param registry Реестр дескрипторов, в который добавляются механизмы.
void registerBuiltinExpressions(abm::core::DescriptorRegistry& registry);

} // namespace abm::expr
