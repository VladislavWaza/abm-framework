#include <gtest/gtest.h>

#include "common/Log.h"

// уровень сообщения превращается в короткое имя для диагностики.
TEST(Log, NamesLevels)
{
  EXPECT_EQ("error", abm::common::levelName(abm::common::LogLevel::Error));
  EXPECT_EQ("warning", abm::common::levelName(abm::common::LogLevel::Warning));
  EXPECT_EQ("info", abm::common::levelName(abm::common::LogLevel::Info));
  EXPECT_EQ("debug", abm::common::levelName(abm::common::LogLevel::Debug));
}
