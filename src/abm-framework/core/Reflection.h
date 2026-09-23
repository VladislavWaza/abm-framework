#pragma once

#include <string_view>

#include <entt/entt.hpp>

#include "core/entity.h"

namespace abm::core
{

/// Что разрешено делать с полем компонента.
enum class FieldAccess
{
  Write,    ///< Запись из конфига; статистика поле не читает.
  Read,     ///< Только чтение мета-механизмами. По умолчанию.
  ReadWrite ///< И конфиг, и статистика.
}; // enum class FieldAccess

/// Ключ свойства «право поля» в мете: единственное место, знающее имя свойства.
inline constexpr entt::id_type ACCESS_PROP = entt::hashed_string::value("access");

/// Описание компонента T для мета-механизмов: имя в конфиге и регистрация полей с правами.
/// Специализируется в заголовке самого компонента; компонент без специализации для
/// мета-механизмов не существует.
template<typename T>
struct Traits
{
  static_assert(sizeof(T) == 0,
                "У компонента нет специализации abm::core::Traits<T>. Если он нужен конфигу или "
                "статистике, опишите его в заголовке компонента: name и reflect().");
}; // struct Traits

/// Дескриптор компонента: чем он виден мета-механизмам и как его вставить в реестр.
struct ComponentDescriptor
{
  entt::id_type id;                   ///< Идентификатор типа компонента.
  std::string_view name;              ///< Имя компонента в конфиге.
  void (*reflect)();                  ///< Регистрация мета-полей с правами.
  void (*emplace)(registry&, entity); ///< Вставка компонента в реестр для сущности.
}; // struct ComponentDescriptor

/// Получить дескриптор компонента T, зарегистрировав его мета-поля при первом обращении.
/// @return Дескриптор компонента T.
template<typename T>
[[nodiscard]] ComponentDescriptor reflected()
{
  static const bool REGISTERED = []
  {
    Traits<T>::reflect();
    return true;
  }();

  static_cast<void>(REGISTERED);

  return ComponentDescriptor{
    .id = entt::type_hash<T>::value(),
    .name = Traits<T>::name,
    .reflect = &Traits<T>::reflect,
    .emplace = [](registry& reg, const entity e) { reg.emplace<T>(e); },
  };
}

/// Проверить право записи в поле из конфига: помечено Write или ReadWrite.
/// @param field Мета-поле компонента; предполагается существующим.
/// @return true, если поле можно задавать из конфига.
[[nodiscard]] inline bool canWrite(const entt::meta_data& field)
{
  const entt::meta_prop prop = field.prop(ACCESS_PROP);
  return prop && prop.value().cast<FieldAccess>() != FieldAccess::Read;
}

/// Проверить право чтения поля мета-механизмами: без пометки, Read или ReadWrite.
/// @param field Мета-поле компонента; предполагается существующим.
/// @return true, если поле видно статистике и дампам.
[[nodiscard]] inline bool canRead(const entt::meta_data& field)
{
  const entt::meta_prop prop = field.prop(ACCESS_PROP);
  return !prop || prop.value().cast<FieldAccess>() != FieldAccess::Write;
}

/// Прочитать поле компонента, взятого средствами меты.
/// @param component Компонент как meta_any; поле ищется в его типе.
/// @param field Идентификатор поля.
/// @return Значение поля или невалидный meta_any, если такого поля нет.
[[nodiscard]] inline entt::meta_any metaGet(const entt::meta_any& component, const entt::id_type field)
{
  const entt::meta_data data = component.type().data(field);
  return data ? data.get(entt::meta_handle{component}) : entt::meta_any{};
}

/// Записать поле компонента, взятого средствами меты.
/// @param component Компонент как meta_any (неконстантный).
/// @param field Идентификатор поля.
/// @param value Значение для записи.
/// @return true, если поле найдено и значение совместимо с его типом.
[[nodiscard]] inline bool metaSet(entt::meta_any& component, const entt::id_type field, const entt::meta_any& value)
{
  const entt::meta_data data = component.type().data(field);
  return data && data.set(entt::meta_handle{component}, value);
}

} // namespace abm::core
