#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace abm::config
{

/// Степень серьёзности диагностики.
enum class Severity
{
  Error,  ///< Симуляцию собирать нельзя.
  Warning ///< Собирать можно, но на что-то стоит посмотреть.
}; // enum class Severity

/// Одна запись диагностики: место в конфиге и объяснение для человека.
struct Diagnostic
{
  Severity severity;   ///< Ошибка или предупреждение.
  std::string key;     ///< Путь по конфигу, например `model.params.p`.
  std::string message; ///< Что не так.
}; // struct Diagnostic

/// Значение из конфига: дерево из скаляров, списков и словарей.
///
/// Один вид значения на все случаи — константа, выражение (строка), набор параметров
/// (словарь), список правил или весов. Разбор хранит дерево как есть; смысл именам
/// придаёт этап планирования.
class Value
{
public:
  /// Чем значение может быть. Порядок видов совпадает с порядком Storage.
  enum class Kind
  {
    Null,    ///< Ключ есть, значения нет.
    Boolean, ///< Логическое.
    Integer, ///< Целое.
    Number,  ///< Дробное.
    Text,    ///< Строка, в том числе выражение.
    List,    ///< Последовательность значений.
    Map      ///< Словарь значений.
  }; // enum class Kind

  /// Хранилище значения: вид числа — индекс в этом варианте.
  using Storage = std::variant<std::monostate, bool, std::int64_t, double, std::string,
                               std::vector<Value>, std::map<std::string, Value>>;

  Value() = default;

  Value(bool value) : storage_{value} {}

  Value(std::int64_t value) : storage_{value} {}

  Value(double value) : storage_{value} {}

  Value(std::string value) : storage_{std::move(value)} {}

  Value(std::vector<Value> value) : storage_{std::move(value)} {}

  Value(std::map<std::string, Value> value) : storage_{std::move(value)} {}

  /// Вид значения.
  /// @return Вид, соответствующий положенному в значение.
  [[nodiscard]] Kind kind() const
  {
    return static_cast<Kind>(storage_.index());
  }

  /// Значение, положенное как логическое.
  /// @return Логическое значение.
  [[nodiscard]] const bool& asBoolean() const
  {
    return std::get<bool>(storage_);
  }

  /// Значение, положенное как целое.
  /// @return Целое значение.
  [[nodiscard]] std::int64_t asInteger() const
  {
    return std::get<std::int64_t>(storage_);
  }

  /// Значение, положенное как дробное.
  /// @return Дробное значение.
  [[nodiscard]] double asNumber() const
  {
    return std::get<double>(storage_);
  }

  /// Значение, положенное как строка или выражение.
  /// @return Строковое значение.
  [[nodiscard]] const std::string& asText() const
  {
    return std::get<std::string>(storage_);
  }

  /// Значение, положенное как список.
  /// @return Список значений.
  [[nodiscard]] const std::vector<Value>& asList() const
  {
    return std::get<std::vector<Value>>(storage_);
  }

  /// Значение, положенное как словарь.
  /// @return Словарь значений по именам.
  [[nodiscard]] const std::map<std::string, Value>& asMap() const
  {
    return std::get<std::map<std::string, Value>>(storage_);
  }

private:
  Storage storage_; ///< Что за значение.
}; // class Value

/// Узел-механизм: имя механизма и его параметры.
///
/// Так описывается всё, что выбирается из конфига по имени: `type` — имя, которое
/// найдёт этап планирования, `params` — значения этого механизма по именам.
struct Spec
{
  std::string type;                    ///< Имя механизма.
  std::map<std::string, Value> params; ///< Параметры механизма.
}; // struct Spec

/// Популяция агентов.
struct AgentsConfig
{
  std::int64_t count{}; ///< Число агентов.
}; // struct AgentsConfig

/// Временной горизонт прогона.
struct TimeConfig
{
  std::int64_t steps{}; ///< Число шагов моделирования.
}; // struct TimeConfig

/// Куда писать временные ряды.
struct OutputConfig
{
  std::string format{"csv"}; ///< Формат записи.
  std::string path;          ///< Путь к файлу.
}; // struct OutputConfig

/// Метрика вывода: имя колонки и механизм её расчёта.
struct MetricSpec
{
  std::string name; ///< Имя метрики — заголовок колонки.
  Spec aggregate;   ///< Агрегация: `type` — имя, `params` — её значения (например, `field`).
}; // struct MetricSpec

/// Разобранный конфиг прогона — вход этапа планирования.
struct SimulationConfig
{
  Spec model;                         ///< Правило принятия решения.
  AgentsConfig agents;                ///< Популяция.
  TimeConfig time;                    ///< Горизонт моделирования.
  std::int64_t seed{};                ///< Сид генератора случайных чисел.
  std::optional<OutputConfig> output; ///< Куда писать ряды; не задано — решает точка входа.
  std::vector<MetricSpec> statistics; ///< Метрики вывода; пусто — только колонка шага.
}; // struct SimulationConfig

/// Итог разбора конфига: сам конфиг (если ошибок нет) и всё, что нашлось по пути.
struct LoadResult
{
  std::optional<SimulationConfig> config; ///< Заполнен только при отсутствии ошибок.
  std::vector<Diagnostic> diagnostics;    ///< Ошибки и предупреждения в порядке обхода.

  /// Есть ли среди диагностик хотя бы одна ошибка.
  /// @return true, если конфиг принимать нельзя.
  [[nodiscard]] bool hasErrors() const
  {
    for(const Diagnostic& diagnostic : diagnostics)
    {
      if(diagnostic.severity == Severity::Error)
        return true;
    }

    return false;
  }
}; // struct LoadResult

} // namespace abm::config
