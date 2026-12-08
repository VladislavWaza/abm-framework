#pragma once

#include <string>
#include <string_view>

namespace abm::plan
{

/// Собрать сообщение из сущности и текста.
/// @param label Сущность, к которой относится сообщение.
/// @param text Что не так.
/// @return Текст для common::Message.
[[nodiscard]] inline std::string joinLabelAndText(const std::string_view label, const std::string_view text)
{
  return label.empty() ? std::string{text} : std::string{label} + ": " + std::string{text};
}

} // namespace abm::plan
