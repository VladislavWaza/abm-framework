#include "config/ConfigTypes.h"

#include <cmath>
#include <limits>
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

std::optional<bool> Value::toBoolean() const
{
  if(type() == Type::Boolean)
    return asBoolean();

  if(type() == Type::Integer && (asInteger() == 0 || asInteger() == 1))
    return asInteger() == 1;

  if(type() == Type::Real && (asReal() == 0.0 || asReal() == 1.0))
    return asReal() == 1.0;

  return std::nullopt;
}

std::optional<std::int64_t> Value::toInteger() const
{
  if(type() == Type::Integer)
    return asInteger();

  if(type() != Type::Real)
    return std::nullopt;

  const double value = asReal();

  if(!std::isfinite(value) || value < static_cast<double>(std::numeric_limits<std::int64_t>::min()) ||
     value >= static_cast<double>(std::numeric_limits<std::int64_t>::max()))
  {
    return std::nullopt;
  }

  return static_cast<std::int64_t>(value);
}

std::optional<double> Value::toReal() const
{
  if(type() == Type::Integer)
    return static_cast<double>(asInteger());

  if(type() == Type::Real)
    return asReal();

  return std::nullopt;
}

bool Value::isFractional() const
{
  return type() == Type::Real && asReal() != std::trunc(asReal());
}

bool LoadResult::hasErrors() const
{
  return abm::common::hasErrors(messages);
}

} // namespace abm::config
