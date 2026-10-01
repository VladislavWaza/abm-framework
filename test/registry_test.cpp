#include <memory>
#include <string>

#include <gtest/gtest.h>

#include <entt/entt.hpp>

#include "components/BassParams.h"
#include "components/State.h"
#include "core/DescriptorRegistry.h"
#include "core/Descriptors.h"
#include "core/Reflection.h"
#include "core/System.h"
#include "core/SystemRegistry.h"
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
  const abm::core::SystemDescriptor descriptor = abm::core::system<ProbeSystem>("probe");

  EXPECT_EQ("probe", descriptor.name);
  EXPECT_EQ(abm::core::Phase::Decision, descriptor.phase);
  EXPECT_EQ(7, descriptor.priority);
}

/// @brief Зарегистрированная система создаётся фабрикой.
TEST(SystemRegistry, CreatesRegisteredSystem)
{
  abm::core::SystemRegistry registry;
  registry.registerSystem<ProbeSystem>("probe");

  const std::unique_ptr<abm::core::System> system = registry.create("probe");

  ASSERT_TRUE(system);
  EXPECT_TRUE(dynamic_cast<ProbeSystem*>(system.get()) != nullptr);

  abm::core::registry world;
  system->run(world);
}

/// @brief Неизвестная система не создаётся.
TEST(SystemRegistry, ReturnsNullForUnknownSystem)
{
  const abm::core::SystemRegistry registry;

  EXPECT_FALSE(registry.create("nope"));
}

/// @brief Регистрация модели отражает её компоненты: поля сразу видны мета-механизмам.
TEST(DescriptorRegistry, ReflectsComponentsWhenRegisteringModel)
{
  using namespace entt::literals;

  abm::core::DescriptorRegistry registry;

  registry.registerDescriptor("bass", abm::core::ModelDescriptor{
                                        .components = {abm::core::componentDescriptor<abm::components::State>(),
                                                       abm::core::componentDescriptor<abm::components::BassParams>()},
                                        .systems = {abm::core::system<ProbeSystem>("probe")},
                                        .bufferedComponents = {},
                                      });

  const entt::meta_data p = entt::resolve<abm::components::BassParams>().data("p"_hs);
  const entt::meta_data adopted = entt::resolve<abm::components::State>().data("adopted"_hs);

  ASSERT_TRUE(p);
  ASSERT_TRUE(adopted);
  EXPECT_TRUE(abm::core::canWrite(p));

  const abm::core::ModelDescriptor* model = registry.get("bass");

  ASSERT_TRUE(model != nullptr);
  ASSERT_EQ(2u, model->components.size());
  ASSERT_EQ(1u, model->systems.size());
  EXPECT_EQ("probe", model->systems[0].name);

  EXPECT_FALSE(registry.get("nope"));
}

/// @brief Агрегации среза живут в том же реестре дескрипторов.
TEST(DescriptorRegistry, RegistersBuiltinAggregations)
{
  abm::core::DescriptorRegistry registry;

  abm::core::registerBuiltinAggregations(registry);

  EXPECT_TRUE(registry.containsAggregation("count"));
  EXPECT_TRUE(registry.containsAggregation("mean"));
  EXPECT_TRUE(registry.containsAggregation("sum"));
  EXPECT_FALSE(registry.containsAggregation("median"));
}

/// @brief Композиционный корень регистрирует агрегации через оба реестра.
TEST(RegisterAll, RegistersAggregationsThroughCompositionRoot)
{
  abm::core::SystemRegistry systems;
  abm::core::DescriptorRegistry descriptors;

  abm::registerAll(systems, descriptors);

  EXPECT_TRUE(descriptors.containsAggregation("count"));
}
