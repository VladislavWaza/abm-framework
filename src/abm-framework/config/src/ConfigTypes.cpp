#include "config/ConfigTypes.h"

#include <utility>

namespace abm::config
{

Value::Value() = default;

Value::Value(const bool value) : m_storage{value} {}

Value::Value(const std::int64_t value) : m_storage{value} {}

Value::Value(const double value) : m_storage{value} {}

Value::Value(std::string value) : m_storage{std::move(value)} {}

Value::Value(std::vector<Value> value) : m_storage{std::move(value)} {}

Value::Value(std::map<std::string, Value> value) : m_storage{std::move(value)} {}

Value::Type Value::type() const
{
  return static_cast<Type>(m_storage.index());
}

bool Value::asBoolean() const
{
  return std::get<bool>(m_storage);
}

std::int64_t Value::asInteger() const
{
  return std::get<std::int64_t>(m_storage);
}

double Value::asReal() const
{
  return std::get<double>(m_storage);
}

const std::string& Value::asText() const
{
  return std::get<std::string>(m_storage);
}

const std::vector<Value>& Value::asList() const
{
  return std::get<std::vector<Value>>(m_storage);
}

const std::map<std::string, Value>& Value::asMap() const
{
  return std::get<std::map<std::string, Value>>(m_storage);
}

bool LoadResult::hasErrors() const
{
  for(const abm::common::Message& message : messages)
  {
    if(message.level == abm::common::LogLevel::Error)
      return true;
  }

  return false;
}

} // namespace abm::config
