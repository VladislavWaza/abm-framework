#include <memory>
#include <string_view>

#include <gtest/gtest.h>

#include <entt/entt.hpp>

#include "components/BassParams.h"
#include "components/State.h"
#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "core/System.h"
#include "main/RegisterAll.h"

namespace
{

/// Пробная система: место в шаге объявлено внутри класса.
class ProbeSystem : public abm::core::System
{
public:
  static constexpr abm::core::Phase PHASE = abm::core::Phase::Decision; ///< Фаза системы.
  static constexpr int PRIORITY = 7;                                     ///< Порядок внутри фазы.

  void run(abm::core::registry&) override
  {
  }
}; // class ProbeSystem

} // namespace

/// @brief Дескриптор системы производится из её класса: имя, фаза, приоритет.
TEST(SystemDescriptor, ProducesPlaceInStepFromSystemClass)
{
  const abm::core::SystemDescriptor descriptor = abm::core::makeSystemDescriptor<ProbeSystem>("probe");

  EXPECT_EQ("probe", descriptor.name);
  EXPECT_EQ(abm::core::Phase::Decision, descriptor.phase);
  EXPECT_EQ(7, descriptor.priority);
}

/// @brief Дескриптор системы создаёт её через свою фабрику.
TEST(SystemDescriptor, CreatesSystemThroughDescriptorFactory)
{
  const abm::core::SystemDescriptor descriptor = abm::core::makeSystemDescriptor<ProbeSystem>("probe");

  ASSERT_TRUE(descriptor.create != nullptr);

  const std::unique_ptr<abm::core::System> system = descriptor.create();

  ASSERT_TRUE(system);
  EXPECT_TRUE(dynamic_cast<ProbeSystem*>(system.get()) != nullptr);

  abm::core::registry world;
  system->run(world);
}

/// @brief Регистрация модели отражает её компоненты: поля сразу видны мета-механизмам.
TEST(DescriptorRegistry, ReflectsComponentsWhenRegisteringModel)
{
  using namespace entt::literals;

  abm::core::DescriptorRegistry registry;

  registry.registerModelDescriptor("bass", abm::core::ModelDescriptor{
                                              .components = {abm::core::makeComponentDescriptor<abm::components::State>(),
                                                             abm::core::makeComponentDescriptor<abm::components::BassParams>()},
                                              .systems = {abm::core::makeSystemDescriptor<ProbeSystem>("probe")},
                                              .bufferedComponents = {},
                                            });

  const entt::meta_data p = entt::resolve<abm::components::BassParams>().data("p"_hs);

  ASSERT_TRUE(p);
  EXPECT_TRUE(abm::core::canWrite(p));

  const abm::core::ModelDescriptor* model = registry.getModelDescriptor("bass");

  ASSERT_TRUE(model != nullptr);
  ASSERT_EQ(2u, model->components.size());

  EXPECT_FALSE(registry.getModelDescriptor("nope"));
}

/// @brief Встроенные агрегации лежат в том же реестре дескрипторов.
TEST(DescriptorRegistry, RegistersBuiltinAggregations)
{
  abm::core::DescriptorRegistry registry;

  abm::core::registerBuiltinAggregations(registry);

  for(const std::string_view name : {"count", "sum", "mean", "min", "max", "median", "variance", "stddev"})
  {
    const abm::core::AggregationDescriptor* descriptor = registry.getAggregationDescriptor(name);
    ASSERT_NE(nullptr, descriptor) << name;
    EXPECT_NE(nullptr, descriptor->create) << name;
  }

  EXPECT_EQ(nullptr, registry.getAggregationDescriptor("quantile"));
}

/// @brief Композиционный корень регистрирует агрегации.
TEST(RegisterAll, RegistersAggregationsThroughCompositionRoot)
{
  abm::core::DescriptorRegistry descriptors;

  abm::registerAll(descriptors);

  EXPECT_NE(nullptr, descriptors.getAggregationDescriptor("count"));
}
