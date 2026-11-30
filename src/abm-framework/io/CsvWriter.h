#pragma once

#include <optional>
#include <string>
#include <vector>

#include "common/Log.h"

namespace abm::io
{

/// Запись таблицы в CSV-файл.
class CsvWriter
{
public:
  /// Записать таблицу в CSV.
  /// @param path Путь к файлу.
  /// @param header Заголовок колонок.
  /// @param rows Строки; длина каждой равна header.size().
  /// @return Сообщение об ошибке или nullopt.
  std::optional<abm::common::Message> write(const std::string& path, const std::vector<std::string>& header,
                                            const std::vector<std::vector<std::string>>& rows) const;
}; // class CsvWriter

} // namespace abm::io
