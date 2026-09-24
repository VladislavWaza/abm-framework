#pragma once

#include <string>

#include <yaml-cpp/yaml.h>

#include "config/ConfigTypes.h"

namespace abm::config
{

/// Разбор YAML-конфига в SimulationConfig: единственное место, знающее структуру конфига.
///
/// Проверяет форму — состав блоков, вид значений, неизвестные ключи, — но не имена:
/// ни имена механизмов, ни имена параметров. Имена проверяет этап планирования.
/// Найденное не сообщается по одной ошибке: они собираются списком, чтобы пользователь
/// видел всё сразу.
class ConfigLoader
{
public:
  /// Разобрать уже прочитанный YAML-документ.
  /// @param root Корень документа.
  /// @return Конфиг (только при отсутствии ошибок) и диагностика разбора.
  [[nodiscard]] LoadResult load(const YAML::Node& root) const;

  /// Прочитать файл и разобрать его.
  /// @param path Путь к YAML-файлу.
  /// @return Конфиг (только при отсутствии ошибок) и диагностика, включая ошибку чтения файла.
  [[nodiscard]] LoadResult loadFile(const std::string& path) const;
}; // class ConfigLoader

} // namespace abm::config
