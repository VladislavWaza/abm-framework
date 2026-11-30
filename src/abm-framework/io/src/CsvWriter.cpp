#include "io/CsvWriter.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <system_error>
#include <utility>

namespace abm::io
{

namespace
{

/// Экранировать поле CSV.
/// @param value Поле в исходном виде.
/// @return Поле, пригодное для записи в CSV.
std::string escapeField(const std::string& value)
{
  if(value.find_first_of(",\"\n\r") == std::string::npos)
    return value;

  std::string escaped;
  escaped.reserve(value.size() + 2);
  escaped.push_back('"');

  for(const char symbol : value)
  {
    if(symbol == '"')
      escaped.push_back('"');

    escaped.push_back(symbol);
  }

  escaped.push_back('"');
  return escaped;
}

/// Записать строку CSV.
/// @param out Поток вывода.
/// @param fields Поля строки.
void writeRow(std::ostream& out, const std::vector<std::string>& fields)
{
  for(std::size_t index = 0; index < fields.size(); ++index)
  {
    if(index != 0)
      out << ',';

    out << escapeField(fields[index]);
  }

  out << '\n';
}

} // namespace

std::optional<abm::common::Message> CsvWriter::write(const std::string& path,
                                                     const std::vector<std::string>& header,
                                                     const std::vector<std::vector<std::string>>& rows) const
{
  for(const std::vector<std::string>& row : rows)
  {
    if(row.size() != header.size())
      return abm::common::Message{abm::common::LogLevel::Error, "строка CSV не совпадает с заголовком"};
  }

  const std::filesystem::path output{path};
  const std::filesystem::path parent = output.parent_path();

  if(!parent.empty())
  {
    std::error_code error;
    std::filesystem::create_directories(parent, error);

    if(error)
      return abm::common::Message{abm::common::LogLevel::Error,
                                 "не удалось создать каталог " + parent.string() + ": " + error.message()};
  }

  std::ofstream file{output, std::ios::out | std::ios::trunc};

  if(!file)
    return abm::common::Message{abm::common::LogLevel::Error, "не удалось открыть " + path};

  writeRow(file, header);

  for(const std::vector<std::string>& row : rows)
    writeRow(file, row);

  file.flush();

  if(!file)
    return abm::common::Message{abm::common::LogLevel::Error, "не удалось записать " + path};

  return std::nullopt;
}

} // namespace abm::io
