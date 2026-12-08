#pragma once

#include <type_traits>
#include <utility>

#include <entt/entt.hpp>

#include "core/Descriptors.h"
#include "core/Value.h"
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

/// Чтение поля у экземпляра компонента.
using FieldReader = Value (*)(const void* instance);
/// Запись значения в поле экземпляра компонента.
using FieldWriter = void (*)(void* instance, const Value& value);

/// Доступ к полю: как читать и как писать значение без обращения к мете.
struct FieldAccessor
{
  FieldReader read{nullptr};   ///< Чтение поля; nullptr, если читать нельзя.
  FieldWriter write{nullptr};  ///< Запись поля; nullptr, если писать нельзя.
}; // struct FieldAccessor

/// Поле компонента, найденное по имени: где искать значение и как к нему ходить.
struct FieldReference
{
  entt::id_type component;      ///< Тип компонента.
  entt::id_type field;          ///< Имя поля в мете компонента.
  FieldReader read{nullptr};    ///< Чтение значения поля.
  FieldWriter write{nullptr};   ///< Запись значения поля.
}; // struct FieldReference

/// Ключ свойства «право поля» в мете: единственное место, знающее имя свойства.
inline constexpr entt::id_type ACCESS_PROP = entt::hashed_string::value("access");

/// Ключ свойства «типизированный доступ к полю».
inline constexpr entt::id_type ACCESSOR_PROP = entt::hashed_string::value("accessor");

/// Описание компонента T для мета-механизмов: регистрация его полей с правами.
/// Специализируется в заголовке самого компонента; компонент без специализации для
/// мета-механизмов не существует.
template<typename T>
struct Traits
{
  static_assert(sizeof(T) == 0,
                "У компонента нет специализации abm::core::Traits<T>. Если он нужен конфигу или "
                "статистике, опишите его в заголовке компонента: reflect().");
}; // struct Traits

/// Тип поля-члена по указателю на член.
template<typename T, auto Member>
using MemberType = std::remove_reference_t<decltype(std::declval<T&>().*Member)>;

/// Сгенерировать доступ к полю по указателю на член.
/// @param access Право поля: какая операция разрешена.
/// @return Аксессоры разрешённых операций; для неподдерживаемого типа — пустые.
template<typename T, auto Member>
[[nodiscard]] FieldAccessor makeAccessor(const FieldAccess access)
{
  using Field = MemberType<T, Member>;

  FieldAccessor accessor{};

  if constexpr(std::is_arithmetic_v<Field>)
  {
    if(access != FieldAccess::Write)
      accessor.read = +[](const void* instance) -> Value
      {
        const Field value = static_cast<const T*>(instance)->*Member;

        if constexpr(std::is_same_v<Field, bool>)
          return Value{value};
        else if constexpr(std::is_integral_v<Field>)
          return Value{std::int64_t{value}};
        else
          return Value{static_cast<double>(value)};
      };

    if(access != FieldAccess::Read && !std::is_const_v<Field>)
      accessor.write = +[](void* instance, const Value& value)
      {
        Field& target = static_cast<T*>(instance)->*Member;

        if constexpr(std::is_same_v<Field, bool>)
          target = toBoolean(value);
        else if constexpr(std::is_integral_v<Field>)
          target = static_cast<Field>(toInteger(value));
        else
          target = static_cast<Field>(toReal(value));
      };
  }

  return accessor;
}

/// Зарегистрировать поле компонента: права и типизированный доступ.
/// @param factory Фабрика меты компонента.
/// @param id Имя поля в мете.
/// @param access Право поля.
template<typename T, auto Member>
void registerField(entt::meta_factory<T>& factory, const entt::id_type id, const FieldAccess access)
{
  factory.template data<Member>(id)
    .prop(ACCESS_PROP, access)
    .prop(ACCESSOR_PROP, makeAccessor<T, Member>(access));
}

/// Доступ к полю, записанный при его регистрации.
/// @param field Мета-поле компонента.
/// @return Аксессоры поля; пустые, если поле зарегистрировано в обход registerField.
[[nodiscard]] inline FieldAccessor accessorOf(const entt::meta_data& field)
{
  const entt::meta_prop prop = field.prop(ACCESSOR_PROP);

  return prop ? prop.value().cast<FieldAccessor>() : FieldAccessor{};
}

/// Получить дескриптор компонента T: чем он виден мета-механизмам и как его вставить в реестр.
/// @return Дескриптор компонента T.
template<typename T>
[[nodiscard]] ComponentDescriptor makeComponentDescriptor()
{
  return ComponentDescriptor{
    .id = entt::type_hash<T>::value(),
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

} // namespace abm::core
