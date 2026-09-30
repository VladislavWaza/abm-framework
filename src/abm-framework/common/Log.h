#pragma once

#include <string>

namespace abm::common
{

/// Уровень сообщения.
enum class LogLevel
{
  Error,   ///< Так работать нельзя.
  Warning, ///< Работать можно, но на что-то стоит посмотреть.
  Info,    ///< Обычный ход работы.
  Debug    ///< Подробности для отладки.
}; // enum class LogLevel

/// Сообщение о найденной проблеме.
struct Message
{
  LogLevel level;   ///< Насколько серьёзно.
  std::string text; ///< Что именно не так.
}; // struct Message

} // namespace abm::common
