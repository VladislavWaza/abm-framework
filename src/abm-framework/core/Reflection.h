#pragma once

#include <cassert>
#include <optional>

#include <entt/entt.hpp>

#include "core/Descriptors.h"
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

/// Читатель значения поля из мета-обёртки.
using FieldReader = Value (*)(const entt::meta_any&);
/// Писатель значения поля в мета-обёртку.
using FieldWriter = bool (*)(entt::meta_any&, entt::id_type, const Value&);

/// Поле компонента, найденное по имени: где искать значение.
struct FieldReference
{
  entt::id_type component;      ///< Тип компонента.
  entt::id_type field;          ///< Имя поля в мете компонента.
  FieldReader read{nullptr};    ///< Чтение значения поля.
  FieldWriter write{nullptr};   ///< Запись значения поля.
}; // struct FieldReference

/// Ключ свойства «право поля» в мете: единственное место, знающее имя свойства.
inline constexpr entt::id_type ACCESS_PROP = entt::hashed_string::value("access");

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
/// @param component Компонент как meta_any
/// @param field Идентификатор поля.
/// @param value Значение для записи.
/// @return true, если поле найдено и значение совместимо с его типом.
[[nodiscard]] inline bool metaSet(entt::meta_any& component, const entt::id_type field, const entt::meta_any& value)
{
  const entt::meta_data data = component.type().data(field);
  return data && data.set(entt::meta_handle{component}, value);
}

/// Прочитать bool-поле.
/// @param value Значение поля.
/// @return Значение bool.
[[nodiscard]] inline Value readBoolean(const entt::meta_any& value)
{
  return Value{value.cast<bool>()};
}

/// Прочитать целое поле.
/// @param value Значение поля.
/// @return Значение int64.
[[nodiscard]] inline Value readInteger(const entt::meta_any& value)
{
  entt::meta_any converted = value;
  const bool allowed = converted.allow_cast<std::int64_t>();
  assert(allowed);
  static_cast<void>(allowed);
  return Value{converted.cast<std::int64_t>()};
}

/// Прочитать вещественное поле.
/// @param value Значение поля.
/// @return Значение double.
[[nodiscard]] inline Value readReal(const entt::meta_any& value)
{
  entt::meta_any converted = value;
  const bool allowed = converted.allow_cast<double>();
  assert(allowed);
  static_cast<void>(allowed);
  return Value{converted.cast<double>()};
}

/// Выбрать reader под тип поля.
/// @param fieldType Тип поля.
/// @return Reader или nullptr для неподдерживаемого типа.
[[nodiscard]] inline FieldReader readerFor(const entt::meta_type& fieldType)
{
  if(fieldType.info() == entt::type_id<bool>())
    return &readBoolean;

  if(fieldType.is_integral())
    return &readInteger;

  if(fieldType.is_arithmetic())
    return &readReal;

  return nullptr;
}

/// Записать bool-поле.
/// @param component Компонент.
/// @param field Идентификатор поля.
/// @param value Значение.
/// @return true при успешной записи.
[[nodiscard]] inline bool writeBoolean(entt::meta_any& component, const entt::id_type field, const Value& value)
{
  const auto* flag = std::get_if<bool>(&value);
  return flag && metaSet(component, field, entt::meta_any{*flag});
}

/// Записать целое поле.
/// @param component Компонент.
/// @param field Идентификатор поля.
/// @param value Значение.
/// @return true при успешной записи.
[[nodiscard]] inline bool writeInteger(entt::meta_any& component, const entt::id_type field, const Value& value)
{
  const auto* integer = std::get_if<std::int64_t>(&value);
  return integer && metaSet(component, field, entt::meta_any{*integer});
}

/// Записать вещественное поле.
/// @param component Компонент.
/// @param field Идентификатор поля.
/// @param value Значение.
/// @return true при успешной записи.
[[nodiscard]] inline bool writeReal(entt::meta_any& component, const entt::id_type field, const Value& value)
{
  if(const auto* real = std::get_if<double>(&value))
    return metaSet(component, field, entt::meta_any{*real});

  if(const auto* integer = std::get_if<std::int64_t>(&value))
    return metaSet(component, field, entt::meta_any{static_cast<double>(*integer)});

  if(const auto* flag = std::get_if<bool>(&value))
    return metaSet(component, field, entt::meta_any{*flag ? 1.0 : 0.0});

  return false;
}

/// Выбрать writer под тип поля.
/// @param fieldType Тип поля.
/// @return Writer или nullptr для неподдерживаемого типа.
[[nodiscard]] inline FieldWriter writerFor(const entt::meta_type& fieldType)
{
  if(fieldType.info() == entt::type_id<bool>())
    return &writeBoolean;

  if(fieldType.is_integral())
    return &writeInteger;

  if(fieldType.is_arithmetic())
    return &writeReal;

  return nullptr;
}

} // namespace abm::core
