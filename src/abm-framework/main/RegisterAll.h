#pragma once

#include "core/DescriptorRegistry.h"
#include "core/SystemRegistry.h"

namespace abm
{

/// Зарегистрировать все механизмы фреймворка: системы, модели, агрегации.
/// @param systems Реестр систем — пополняется фабриками.
/// @param descriptors Реестр дескрипторов — пополняется моделями и агрегациями.
void registerAll(abm::core::SystemRegistry& systems, abm::core::DescriptorRegistry& descriptors);

} // namespace abm
