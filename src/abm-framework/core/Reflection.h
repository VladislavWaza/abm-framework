#pragma once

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

/// Поле компонента, найденное по имени: где искать значение.
struct FieldReference
{
  entt::id_type component; ///< Тип компонента.
  entt::id_type field;     ///< Имя поля в мете компонента.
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

/// Преобразовать значение поля из мета-обёртки в общее значение.
/// @param value Значение поля.
/// @return Значение bool/int64/double; при неизвестном типе — 0.0.
[[nodiscard]] inline Value metaValue(const entt::meta_any& value)
{
  if(value.type().info() == entt::type_id<bool>())
    return value.cast<bool>();

  if(value.type().is_integral())
  {
    entt::meta_any converted = value;

    if(converted.allow_cast<std::int64_t>())
      return converted.cast<std::int64_t>();
  }

  if(value.type().is_arithmetic())
  {
    entt::meta_any converted = value;

    if(converted.allow_cast<double>())
      return converted.cast<double>();
  }

  return Value{0.0};
}

/// Преобразовать общее значение в мета-обёртку заданного типа поля.
/// @param value Общее значение.
/// @param fieldType Тип поля.
/// @return Мета-значение или nullopt, если преобразование невозможно.
[[nodiscard]] inline std::optional<entt::meta_any> metaAnyFromValue(const Value& value,
                                                                    const entt::meta_type& fieldType)
{
  entt::meta_any converted = std::visit([](const auto& item) { return entt::meta_any{item}; }, value);

  if(!converted.allow_cast(fieldType))
    return std::nullopt;

  return converted;
}

/// Записать общее значение в поле компонента.
/// @param component Компонент как meta_any.
/// @param field Идентификатор поля.
/// @param value Общее значение.
/// @return true, если поле найдено и значение приведено к его типу.
[[nodiscard]] inline bool metaSetValue(entt::meta_any& component, const entt::id_type field, const Value& value)
{
  const entt::meta_data data = component.type().data(field);

  if(!data)
    return false;

  const std::optional<entt::meta_any> converted = metaAnyFromValue(value, data.type());
  return converted && data.set(entt::meta_handle{component}, *converted);
}

} // namespace abm::core
