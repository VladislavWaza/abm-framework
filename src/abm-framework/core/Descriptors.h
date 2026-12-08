#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include "core/Phase.h"
#include "core/System.h"
#include "core/Value.h"
#include "core/entity.h"

namespace abm::common
{
class Random;
} // namespace abm::common

namespace abm::core
{

/// Дескриптор компонента
struct ComponentDescriptor
{
  entt::id_type id;                   ///< Идентификатор типа компонента.
  void (*reflect)();                  ///< Регистрация мета-полей с правами.
  void (*emplace)(registry&, entity); ///< Вставка компонента в реестр для сущности.
}; // struct ComponentDescriptor

/// Дескриптор системы
struct SystemDescriptor
{
  std::string name;                              ///< Имя системы.
  Phase phase;                                   ///< Фаза, в которой она выполняется.
  int priority;                                  ///< Порядок внутри фазы: меньше — раньше.
  std::unique_ptr<System> (*create)() = nullptr; ///< Создание системы из её класса.
}; // struct SystemDescriptor

/// Дескриптор модели
struct ModelDescriptor
{
  std::vector<ComponentDescriptor> components;   ///< Компоненты модели; они же — область видимости её параметров.
  std::vector<SystemDescriptor> systems;         ///< Системы модели.
  std::vector<entt::id_type> bufferedComponents; ///< Компоненты модели, которым нужен двойной буфер.
}; // struct ModelDescriptor

/// Агрегация как состояние: кормится значениями поля по одному, отдаёт метрику.
class Aggregation
{
public:
  virtual ~Aggregation();

  /// Начать новый шаг: забыть накопленное.
  virtual void reset() = 0;

  /// Учесть значение поля очередной сущности.
  /// @param value Значение поля.
  virtual void add(const Value& value) = 0;
  /// Значение метрики по накопленному.
  virtual Value result() const = 0;
}; // class Aggregation

/// Дескриптор агрегации
struct AggregationDescriptor
{
  /// Создание накопителя под тип поля
  std::unique_ptr<Aggregation> (*create)(const entt::meta_type& fieldType) = nullptr;
}; // struct AggregationDescriptor

/// Аргументы встроенной функции или распределения.
using FunctionArguments = std::span<const Value>;

/// Дескриптор вычислительной функции выражения.
struct FunctionDescriptor
{
  std::size_t arity;                      ///< Требуемое число аргументов.
  Value (*apply)(FunctionArguments args); ///< Вычисление по аргументам.
}; // struct FunctionDescriptor

/// Дескриптор распределения выражения.
/// @note Поток передаётся ссылкой на предварительно объявленный `common::Random`:
/// ядро не зависит от заголовка `common`, поэтому include здесь не нужен.
struct DistributionDescriptor
{
  std::size_t arity;                                              ///< Требуемое число аргументов.
  Value (*sample)(FunctionArguments args, common::Random& random); ///< Одна выборка.
}; // struct DistributionDescriptor

/// Создать дескриптор системы из её класса
/// @param name Имя системы.
/// @return Дескриптор системы.
template<typename S>
[[nodiscard]] SystemDescriptor makeSystemDescriptor(std::string name)
{
  static_assert(requires { S::PHASE; }, "система должна объявить static constexpr PHASE");
  static_assert(requires { S::PRIORITY; }, "система должна объявить static constexpr PRIORITY");

  return SystemDescriptor{
    .name = std::move(name),
    .phase = S::PHASE,
    .priority = S::PRIORITY,
    .create = []() -> std::unique_ptr<System> { return std::make_unique<S>(); },
  };
}

/// Идёт ли система left раньше right в шаге симуляции: по фазе, затем по приоритету.
/// @param left Система-кандидат.
/// @param right Система, с которой сравнивают.
/// @return true, если left выполняется раньше right.
bool runsEarlier(const SystemDescriptor& left, const SystemDescriptor& right);

} // namespace abm::core
