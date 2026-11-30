#pragma once

#include <string>
#include <string_view>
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

/// Назвать уровень сообщения для вывода.
/// @param level Уровень сообщения.
/// @return Короткое имя уровня.
inline std::string_view levelName(const LogLevel level)
{
  switch(level)
  {
    case LogLevel::Error:
      return "error";
    case LogLevel::Warning:
      return "warning";
    case LogLevel::Info:
      return "info";
    case LogLevel::Debug:
      return "debug";
  }

  return "message";
}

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
