#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <yaml-cpp/yaml.h>

#include "config/ConfigTypes.h"

namespace abm::config
{

struct ScalarDescriptor;
struct MappingDescriptor;
struct SequenceDescriptor;
struct FieldDescriptor;

/// Разбор YAML-конфига в SimulationConfig.
class ConfigLoader
{
public:
  /// Разобрать прочитанный YAML-документ.
  /// @param root Корень документа.
  /// @return Конфиг (только при отсутствии ошибок) и сообщения разбора.
  [[nodiscard]] LoadResult load(const YAML::Node& root);

  /// Прочитать файл и разобрать его.
  /// @param path Путь к YAML-файлу.
  /// @return Конфиг (только при отсутствии ошибок) и сообщения, включая ошибку чтения файла.
  [[nodiscard]] LoadResult loadFile(const std::string& path);

private:
  /// Добавить ошибку в сообщения.
  /// @param path Путь по конфигу.
  /// @param text Что не так.
  void addMessage(std::string_view path, std::string_view text);

  /// Собрать путь по конфигу.
  static std::string joinPath(std::string_view prefix, std::string_view name);

  /// Собрать путь к элементу списка.
  static std::string joinIndex(std::string_view parent, std::size_t index);

  /// Сообщить о ключах узла, которых нет в описании.
  /// @param yaml Узел конфига.
  /// @param path Путь узла для сообщений.
  /// @param fields Описание полей узла.
  void reportUnknownKeys(const YAML::Node& yaml, std::string_view path, const std::vector<FieldDescriptor>& fields);

  /// Прочитать узел по описанию его полей.
  /// @param yaml Узел конфига.
  /// @param path Путь узла для сообщений.
  /// @param fields Описание полей узла.
  /// @param node[out] Прочитанные значения по ключам описания.
  /// @return true, если узел прочитан без ошибок.
  bool readFields(const YAML::Node& yaml, std::string_view path, const std::vector<FieldDescriptor>& fields,
                  std::map<std::string, Value>& node);

  /// Прочитать поле по описанию.
  /// @param yaml Узел поля.
  /// @param path Путь поля для сообщений.
  /// @param field Описание поля.
  /// @param out[out] Прочитанное значение.
  /// @return true, если поле прочитано без ошибок.
  bool readField(const YAML::Node& yaml, std::string_view path, const FieldDescriptor& field, Value& out);

  /// Прочитать узел-значение.
  /// @copydetails readField
  bool readNode(const ScalarDescriptor& descriptor, const YAML::Node& yaml, std::string_view path, Value& out);

  /// Прочитать узел-словарь.
  /// @copydetails readField
  bool readNode(const MappingDescriptor& descriptor, const YAML::Node& yaml, std::string_view path, Value& out);

  /// Прочитать узел-список.
  /// @copydetails readField
  bool readNode(const SequenceDescriptor& descriptor, const YAML::Node& yaml, std::string_view path, Value& out);

  /// Взять значение узла по ключу: ключ обязателен, его наличие проверено описанием.
  static const Value& getRequiredValue(const std::map<std::string, Value>& node, std::string_view key);

  /// Взять значение узла по ключу: отсутствующий ключ даёт пустое значение.
  static Value getOptionalValue(const std::map<std::string, Value>& node, std::string_view key);

  /// Собрать узел конфига из прочитанных полей.
  /// @param node Прочитанные поля механизма.
  /// @return Узел с именем и деревом значений.
  static Node makeNode(const std::map<std::string, Value>& node);

  /// Собрать группы агентов из прочитанного списка.
  /// @param items Элементы списка групп.
  /// @return Группы агентов.
  static std::vector<AgentGroupConfig> makeAgentGroups(const std::vector<Value>& items);

  /// Собрать метрики из прочитанного списка.
  std::vector<Metric> getMetrics(const std::vector<Value>& items);

  /// Собрать конфиг прогона из прочитанного дерева значений.
  SimulationConfig bindConfig(const std::map<std::string, Value>& root);

  std::vector<abm::common::Message> m_messages; ///< Сообщения текущего разбора.
}; // class ConfigLoader

} // namespace abm::config
