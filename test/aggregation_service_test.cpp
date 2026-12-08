#include <cstdint>
#include <string_view>

#include <gtest/gtest.h>

#include "components/BassParams.h"
#include "core/DescriptorRegistry.h"
#include "core/Reflection.h"
#include "core/Step.h"
#include "expr/AggregationService.h"
#include "main/RegisterAll.h"

namespace
{

using namespace entt::literals;

/// Ссылка на поле p компонента BassParams.
abm::core::FieldReference parameterField()
{
  const entt::meta_data data = entt::resolve<abm::components::BassParams>().data("p"_hs);
  const abm::core::FieldAccessor accessor = abm::core::accessorOf(data);

  return abm::core::FieldReference{
    .component = entt::type_hash<abm::components::BassParams>::value(),
    .field = entt::hashed_string::value("p", 1),
    .read = accessor.read,
    .write = accessor.write,
  };
}

/// Тип поля p для фабрики накопителя.
entt::meta_type parameterType()
{
  return entt::resolve<abm::components::BassParams>().data("p"_hs).type();
}

/// Заселить мир тремя агентами с заданными значениями p.
void fillWorld(abm::core::registry& world)
{
  for(const double value : {0.0, 1.0, 2.0})
  {
    const abm::core::entity agent = world.create();
    world.emplace<abm::components::BassParams>(agent, abm::components::BassParams{value, 0.0});
  }
}

} // namespace

// агрегат — снимок на момент первого обращения в шаге: изменения поля до следующего шага не видны.
TEST(AggregationService, MemoizesWithinStep)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::core::registry world;
  world.ctx().emplace<abm::core::Step>(abm::core::Step{0});
  fillWorld(world);

  const abm::core::AggregationDescriptor* mean = descriptors.getAggregationDescriptor("mean");
  ASSERT_NE(nullptr, mean);

  abm::expr::AggregationService service;

  EXPECT_DOUBLE_EQ(1.0, std::get<double>(service.aggregate(world, *mean, parameterField(), parameterType())));

  for(const abm::core::entity agent : world.view<abm::components::BassParams>())
    world.get<abm::components::BassParams>(agent).p = 7.0;

  EXPECT_DOUBLE_EQ(1.0, std::get<double>(service.aggregate(world, *mean, parameterField(), parameterType())));

  world.ctx().get<abm::core::Step>().value = 1;

  EXPECT_DOUBLE_EQ(7.0, std::get<double>(service.aggregate(world, *mean, parameterField(), parameterType())));
}

// разные агрегаты по одному полю кэшируются раздельно.
TEST(AggregationService, KeepsAggregatesApart)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::core::registry world;
  world.ctx().emplace<abm::core::Step>(abm::core::Step{0});
  fillWorld(world);

  const abm::core::AggregationDescriptor* mean = descriptors.getAggregationDescriptor("mean");
  const abm::core::AggregationDescriptor* sum = descriptors.getAggregationDescriptor("sum");

  ASSERT_NE(nullptr, mean);
  ASSERT_NE(nullptr, sum);

  abm::expr::AggregationService service;

  EXPECT_DOUBLE_EQ(1.0, std::get<double>(service.aggregate(world, *mean, parameterField(), parameterType())));
  EXPECT_DOUBLE_EQ(3.0, std::get<double>(service.aggregate(world, *sum, parameterField(), parameterType())));
}

// invalidate пересчитывает значение в том же шаге (граница фазы).
TEST(AggregationService, InvalidateRecomputesWithinStep)
{
  abm::core::DescriptorRegistry descriptors;
  abm::registerAll(descriptors);

  abm::core::registry world;
  world.ctx().emplace<abm::core::Step>(abm::core::Step{0});
  fillWorld(world);

  const abm::core::AggregationDescriptor* mean = descriptors.getAggregationDescriptor("mean");
  ASSERT_NE(nullptr, mean);

  abm::expr::AggregationService service;

  EXPECT_DOUBLE_EQ(1.0, std::get<double>(service.aggregate(world, *mean, parameterField(), parameterType())));

  for(const abm::core::entity agent : world.view<abm::components::BassParams>())
    world.get<abm::components::BassParams>(agent).p = 7.0;

  service.invalidate();

  EXPECT_DOUBLE_EQ(7.0, std::get<double>(service.aggregate(world, *mean, parameterField(), parameterType())));
}
