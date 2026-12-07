#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <gtest/gtest.h>

#include "io/CsvWriter.h"

namespace
{

/// Прочитать файл целиком.
/// @param path Путь к файлу.
/// @return Содержимое файла.
std::string readFile(const std::filesystem::path& path)
{
  std::ifstream file{path};
  std::ostringstream contents;
  contents << file.rdbuf();
  return contents.str();
}

/// Путь во временном каталоге.
/// @param name Имя файла.
/// @return Полный временный путь.
std::filesystem::path tempPath(const std::string& name)
{
  return std::filesystem::temp_directory_path() / name;
}

} // namespace

// csvWriter пишет заголовок и строки.
TEST(CsvWriter, WritesHeaderAndRows)
{
  const std::filesystem::path path = tempPath("abm_csv_writer_rows.csv");
  std::filesystem::remove(path);

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error =
    writer.write(path.string(), {"step", "adopted", "fraction"}, {{"0", "0", "0.5"}, {"1", "3", "1"}});

  ASSERT_FALSE(error.has_value()) << error->text;
  EXPECT_EQ("step,adopted,fraction\n0,0,0.5\n1,3,1\n", readFile(path));

  std::filesystem::remove(path);
}

// поля с запятой и кавычкой экранируются.
TEST(CsvWriter, EscapesCommaAndQuote)
{
  const std::filesystem::path path = tempPath("abm_csv_writer_escape.csv");
  std::filesystem::remove(path);

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error =
    writer.write(path.string(), {R"(a,b)", R"(say "hi")"}, {{R"(x,y)", R"(he said "no")"}});

  ASSERT_FALSE(error.has_value()) << error->text;
  EXPECT_EQ(R"CSV("a,b","say ""hi"""
"x,y","he said ""no"""
)CSV",
            readFile(path));

  std::filesystem::remove(path);
}

// csvWriter создаёт родительские каталоги.
TEST(CsvWriter, CreatesParentDirectories)
{
  const std::filesystem::path directory = tempPath("abm_csv_writer_nested");
  std::filesystem::remove_all(directory);

  const std::filesystem::path path = directory / "nested" / "out.csv";

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error = writer.write(path.string(), {"step"}, {{"0"}});

  ASSERT_FALSE(error.has_value()) << error->text;
  EXPECT_TRUE(std::filesystem::exists(path));

  std::filesystem::remove_all(directory);
}

// строка другой длины, чем заголовок, отвергается и файл не создаётся.
TEST(CsvWriter, RejectsRowOfDifferentWidth)
{
  const std::filesystem::path path = tempPath("abm_csv_writer_width.csv");
  std::filesystem::remove(path);

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error = writer.write(path.string(), {"step", "value"}, {{"0"}});

  ASSERT_TRUE(error.has_value());
  EXPECT_EQ(abm::common::LogLevel::Error, error->level);
  EXPECT_FALSE(std::filesystem::exists(path));

  std::filesystem::remove(path);
}

// перевод строки внутри поля экранируется кавычками.
TEST(CsvWriter, EscapesLineBreak)
{
  const std::filesystem::path path = tempPath("abm_csv_writer_break.csv");
  std::filesystem::remove(path);

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error = writer.write(path.string(), {"a"}, {{"x\ny"}});

  ASSERT_FALSE(error.has_value()) << error->text;
  EXPECT_EQ("a\n\"x\ny\"\n", readFile(path));

  std::filesystem::remove(path);
}

// недоступный каталог вывода сообщается ошибкой, а не исключением.
TEST(CsvWriter, ReportsUnwritableDirectory)
{
  const std::filesystem::path blocker = tempPath("abm_csv_writer_blocker");
  std::filesystem::remove_all(blocker);

  {
    std::ofstream file{blocker};
    file << "occupied";
  }

  abm::io::CsvWriter writer;
  const std::optional<abm::common::Message> error =
    writer.write((blocker / "out.csv").string(), {"step"}, {{"0"}});

  ASSERT_TRUE(error.has_value());
  EXPECT_EQ(abm::common::LogLevel::Error, error->level);

  std::filesystem::remove_all(blocker);
}
