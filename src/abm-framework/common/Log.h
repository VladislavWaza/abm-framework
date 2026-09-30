#pragma once

#include <string>
#include <vector>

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

/// Есть ли среди сообщений ошибка.
/// @param messages Сообщения в порядке обхода.
/// @return true, если хоть одно сообщение — ошибка.
inline bool hasErrors(const std::vector<Message>& messages)
{
  for(const Message& message : messages)
  {
    if(message.level == LogLevel::Error)
      return true;
  }

  return false;
}

} // namespace abm::common
