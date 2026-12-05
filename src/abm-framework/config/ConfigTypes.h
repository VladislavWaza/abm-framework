#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "common/Log.h"

namespace abm::config
{

/// Значение из конфига.
class Value
{
public:
  /// Вид значения: порядок совпадает с порядком Storage.
  enum class Type
  {
    Null,    ///< Ключ есть, значения нет.
    Boolean, ///< Логическое.
    Integer, ///< Целое.
    Real,    ///< Вещественное число.
    Text,    ///< Строка, в том числе выражение.
    List,    ///< Последовательность значений.
    Map      ///< Словарь значений.
  }; // enum class Type

  /// Хранилище значения: вид числа — индекс в этом варианте.
  using Storage = std::variant<std::monostate, bool, std::int64_t, double, std::string,
                               std::vector<Value>, std::map<std::string, Value>>;

  Value();
  Value(bool value);
  Value(std::int64_t value);
  Value(double value);
  Value(std::string value);
  Value(std::vector<Value> value);
  Value(std::map<std::string, Value> value);

  /// Вид значения.
  Type type() const;

  // Доступ к значению по виду, который вернул type().
  bool asBoolean() const;
  std::int64_t asInteger() const;
  double asReal() const;
  const std::string& asText() const;
  const std::vector<Value>& asList() const;
  const std::map<std::string, Value>& asMap() const;

  // Приведение значения к другому виду; пусто, если привести нельзя.
  std::optional<bool> toBoolean() const;
  std::optional<std::int64_t> toInteger() const;
  std::optional<double> toReal() const;

  /// Есть ли у вещественного значения ненулевая дробная часть.
  bool isFractional() const;

private:
  Storage m_storage; ///< Что за значение.
}; // class Value

/// Узел конфига: имя и дерево значений.
struct Node
{
  std::string type;                    ///< Имя, по которому узел находят.
  std::map<std::string, Value> params; ///< Значения узла по именам.
}; // struct Node

/// Описание группы агентов.
struct AgentGroupConfig
{
  std::string name;                    ///< Имя группы.
  std::int64_t count{};                ///< Число агентов в группе.
  std::map<std::string, Value> params; ///< Переопределения параметров.
}; // struct AgentGroupConfig

/// Описание агентов.
struct AgentsConfig
{
  std::int64_t count{};                 ///< Общее число агентов.
  std::vector<AgentGroupConfig> groups; ///< Явные группы агентов.
}; // struct AgentsConfig

/// Описание времени.
struct TimeConfig
{
  std::int64_t steps{}; ///< Число шагов.
}; // struct TimeConfig

/// Описание вывода.
struct OutputConfig
{
  std::string format; ///< Формат записи.
  std::string path;   ///< Путь к файлу.
}; // struct OutputConfig

/// Описание метрики.
// TODO(ABM_16): заменить Metric на выражение.
struct Metric
{
  std::string name;  ///< Имя метрики — заголовок колонки.
  std::string type;  ///< Агрегация, которой считается метрика.
  std::string param; ///< Имя поля компонента, по которому считается метрика.
}; // struct Metric

/// Разобранный конфиг прогона.
struct SimulationConfig
{
  Node model;                         ///< Правило принятия решения.
  std::optional<Node> network;        ///< Структура взаимодействия.
  AgentsConfig agents;                ///< Популяция.
  TimeConfig time;                    ///< Горизонт моделирования.
  std::int64_t seed{};                ///< Сид генератора случайных чисел.
  OutputConfig output;                ///< Куда писать результат.
  std::vector<Metric> metrics;        ///< Метрики вывода.
}; // struct SimulationConfig

/// Итог разбора конфига.
struct LoadResult
{
  std::optional<SimulationConfig> config;     ///< Заполнен только при отсутствии ошибок.
  std::vector<abm::common::Message> messages; ///< Сообщения в порядке обхода.

  /// Есть ли среди сообщений ошибка.
  bool hasErrors() const;
}; // struct LoadResult

} // namespace abm::config
