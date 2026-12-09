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

// дескриптор системы производится из её класса: имя, фаза, приоритет.
TEST(SystemDescriptor, ProducesPlaceInStepFromSystemClass)
{
  const abm::core::SystemDescriptor descriptor = abm::core::makeSystemDescriptor<ProbeSystem>("probe");

  EXPECT_EQ("probe", descriptor.name);
  EXPECT_EQ(abm::core::Phase::Decision, descriptor.phase);
  EXPECT_EQ(7, descriptor.priority);
}

// дескриптор системы создаёт её через свою фабрику.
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

// регистрация модели отражает её компоненты: поля сразу видны мета-механизмам.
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
  EXPECT_NE(nullptr, abm::core::accessorOf(p).write);

  const abm::core::ModelDescriptor* model = registry.getModelDescriptor("bass");

  ASSERT_TRUE(model != nullptr);
  ASSERT_EQ(2u, model->components.size());

  EXPECT_FALSE(registry.getModelDescriptor("nope"));
}

// композиционный корень регистрирует модель и все встроенные агрегации.
TEST(DescriptorRegistry, RegistersModelAndBuiltinAggregations)
{
  abm::core::DescriptorRegistry registry;

  abm::registerAll(registry);

  for(const std::string_view name : {"count", "sum", "mean", "min", "max", "median", "variance", "stddev"})
  {
    const abm::core::AggregationDescriptor* descriptor = registry.getAggregationDescriptor(name);
    ASSERT_NE(nullptr, descriptor) << name;
    EXPECT_NE(nullptr, descriptor->create) << name;
  }

  EXPECT_EQ(nullptr, registry.getAggregationDescriptor("quantile"));
  EXPECT_NE(nullptr, registry.getModelDescriptor("bass"));
}

// функции и распределения выражений регистрируются композиционным корнем.
TEST(DescriptorRegistry, RegistersExpressionMechanisms)
{
  abm::core::DescriptorRegistry registry;

  abm::registerAll(registry);

  const abm::core::FunctionDescriptor* absoluteValue = registry.getFunctionDescriptor("abs");
  const abm::core::FunctionDescriptor* minimum = registry.getFunctionDescriptor("min");
  const abm::core::FunctionDescriptor* maximum = registry.getFunctionDescriptor("max");

  ASSERT_NE(nullptr, absoluteValue);
  ASSERT_NE(nullptr, minimum);
  ASSERT_NE(nullptr, maximum);
  EXPECT_EQ(1u, absoluteValue->arity);
  EXPECT_EQ(2u, minimum->arity);
  EXPECT_EQ(2u, maximum->arity);

  for(const std::string_view name : {"uniform", "normal", "lognormal", "exponential", "beta"})
  {
    const abm::core::DistributionDescriptor* descriptor = registry.getDistributionDescriptor(name);
    ASSERT_NE(nullptr, descriptor) << name;
    EXPECT_NE(nullptr, descriptor->sample) << name;
  }

  EXPECT_EQ(nullptr, registry.getDistributionDescriptor("poisson"));

  const abm::core::FunctionDescriptor* squareRoot = registry.getFunctionDescriptor("sqrt");
  ASSERT_NE(nullptr, squareRoot);
  EXPECT_EQ(1u, squareRoot->arity);
  EXPECT_EQ(nullptr, registry.getFunctionDescriptor("unknownFunction"));
}

// встроенные функции считают в типе аргументов.
TEST(DescriptorRegistry, AppliesBuiltinFunctions)
{
  abm::core::DescriptorRegistry registry;

  abm::registerAll(registry);

  const abm::core::FunctionDescriptor* absoluteValue = registry.getFunctionDescriptor("abs");
  const abm::core::FunctionDescriptor* minimum = registry.getFunctionDescriptor("min");

  ASSERT_NE(nullptr, absoluteValue);
  ASSERT_NE(nullptr, minimum);

  const abm::core::Value negative[]{std::int64_t{-3}};
  const abm::core::Value pair[]{std::int64_t{5}, std::int64_t{-2}};
  const abm::core::Value realPair[]{std::int64_t{5}, 0.5};

  EXPECT_EQ(abm::core::Value{std::int64_t{3}},
            absoluteValue->apply(abm::core::FunctionArguments{negative}));
  EXPECT_EQ(abm::core::Value{std::int64_t{-2}}, minimum->apply(abm::core::FunctionArguments{pair}));
  EXPECT_EQ(abm::core::Value{0.5}, minimum->apply(abm::core::FunctionArguments{realPair}));
}
