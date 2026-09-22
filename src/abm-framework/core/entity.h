#pragma once

#include <cstdint>

#include <entt/entt.hpp>

namespace abm::core
{

/// Идентификатор сущности — 64-битный, чтобы адресовать до 10^8 агентов.
enum class entity : std::uint64_t {};

/// Реестр EnTT, параметризованный нашим типом сущности.
using registry = entt::basic_registry<entity>;

} // namespace abm::core
