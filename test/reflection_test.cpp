#include <cstddef>

#include <gtest/gtest.h>

#include "components/BassParams.h"
#include "components/State.h"
#include "core/Reflection.h"

namespace
{

using namespace entt::literals;

/// Компонент, который мета-механизмам не описывали: для них его не существует.
struct NeverReflected
{
  double x;
}; // struct NeverReflected

/// Компонент для прав, которых нет у компонентов проекта: Write и Read.
struct ProbeParams
{
  double writable; ///< Помечено Write: конфиг пишет, мета-механизмы не читают.
  double readOnly; ///< Помечено Read: мета-механизмы читают, конфиг не пишет.
}; // struct ProbeParams

/// Компонент только для проверки, что дескриптор сам по себе мету не регистрирует.
struct LazyProbe
{
  double value;
}; // struct LazyProbe

} // namespace

namespace abm::core
{

/// Описание ProbeParams для мета-механизмов.
template<>
struct Traits<ProbeParams>
{
  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<ProbeParams>()
      .data<&ProbeParams::writable>("writable"_hs).prop(ACCESS_PROP, FieldAccess::Write)
      .data<&ProbeParams::readOnly>("read_only"_hs).prop(ACCESS_PROP, FieldAccess::Read);
  }
}; // struct Traits<ProbeParams>

/// Описание LazyProbe для мета-механизмов.
template<>
struct Traits<LazyProbe>
{
  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<LazyProbe>().data<&LazyProbe::value>("value"_hs);
  }
}; // struct Traits<LazyProbe>

} // namespace abm::core

namespace
{

/// @brief Отражение типа регистрирует мета-поля с доступом на чтение и запись
TEST(Reflection, ReflectRegistersMetaFieldsWithReadWriteAccess)
{
  abm::core::Traits<abm::components::BassParams>::reflect();

  const abm::core::ComponentDescriptor descriptor = abm::core::makeComponentDescriptor<abm::components::BassParams>();

  const entt::meta_data p = entt::resolve<abm::components::BassParams>().data("p"_hs);
  const entt::meta_data q = entt::resolve<abm::components::BassParams>().data("q"_hs);

  ASSERT_TRUE(p);
  ASSERT_TRUE(q);
  EXPECT_TRUE(abm::core::canWrite(p));
  EXPECT_TRUE(abm::core::canRead(p));
  EXPECT_TRUE(abm::core::canWrite(q));
  EXPECT_TRUE(abm::core::canRead(q));

  EXPECT_EQ(entt::type_hash<abm::components::BassParams>::value(), descriptor.id);
  EXPECT_TRUE(descriptor.reflect != nullptr);
  EXPECT_TRUE(descriptor.emplace != nullptr);
}

/// @brief Дескриптор компонента не регистрирует мету — её регистрирует владелец регистрации.
TEST(Reflection, ComponentDescriptorDoesNotRegisterMeta)
{
  const abm::core::ComponentDescriptor descriptor = abm::core::makeComponentDescriptor<LazyProbe>();

  EXPECT_EQ(entt::type_hash<LazyProbe>::value(), descriptor.id);
  EXPECT_FALSE(entt::resolve<LazyProbe>().data("value"_hs));

  abm::core::Traits<LazyProbe>::reflect();

  EXPECT_TRUE(entt::resolve<LazyProbe>().data("value"_hs));
}

/// @brief Повторное отражение типа не меняет его дескриптор и регистрацию полей.
TEST(Reflection, ReflectIsIdempotent)
{
  abm::core::Traits<abm::components::BassParams>::reflect();
  abm::core::Traits<abm::components::BassParams>::reflect();

  const abm::core::ComponentDescriptor first = abm::core::makeComponentDescriptor<abm::components::BassParams>();
  const abm::core::ComponentDescriptor second = abm::core::makeComponentDescriptor<abm::components::BassParams>();
  const entt::meta_data p = entt::resolve<abm::components::BassParams>().data("p"_hs);

  ASSERT_TRUE(p);
  EXPECT_TRUE(abm::core::canWrite(p));
  EXPECT_EQ(first.id, second.id);
}

/// @brief Поле без свойства доступа доступно только на чтение.
TEST(Reflection, FieldWithoutAccessPropIsReadOnly)
{
  abm::core::Traits<abm::components::State>::reflect();

  const entt::meta_data adopted = entt::resolve<abm::components::State>().data("adopted"_hs);

  ASSERT_TRUE(adopted);
  EXPECT_FALSE(abm::core::canWrite(adopted));
  EXPECT_TRUE(abm::core::canRead(adopted));
}

/// @brief Поле с доступом write не читается, поле read_only не пишется.
TEST(Reflection, FieldAccessWriteIsNotReadable)
{
  abm::core::Traits<ProbeParams>::reflect();

  const entt::meta_data writable = entt::resolve<ProbeParams>().data("writable"_hs);
  const entt::meta_data readOnly = entt::resolve<ProbeParams>().data("read_only"_hs);

  ASSERT_TRUE(writable);
  ASSERT_TRUE(readOnly);
  EXPECT_TRUE(abm::core::canWrite(writable));
  EXPECT_FALSE(abm::core::canRead(writable));
  EXPECT_FALSE(abm::core::canWrite(readOnly));
  EXPECT_TRUE(abm::core::canRead(readOnly));
}

/// @brief Тип без рефлексии не виден в реестре EnTT.
TEST(Reflection, ComponentWithoutReflectionIsInvisible)
{
  const entt::meta_type neverReflected = entt::resolve<NeverReflected>();

  EXPECT_FALSE(neverReflected.data("x"_hs));

  std::size_t registered = 0;

  for(const auto& entry : entt::resolve())
    registered += static_cast<std::size_t>(entry.second == neverReflected);

  EXPECT_EQ(0u, registered);
}

/// @brief Значение, записанное через metaSet, читается обратно через metaGet.
TEST(Reflection, MetaSetWritesFieldAndMetaGetReadsItBack)
{
  abm::core::Traits<abm::components::BassParams>::reflect();

  abm::components::BassParams params{0.01, 0.05};
  entt::meta_any component = entt::forward_as_meta(params);

  ASSERT_TRUE(abm::core::metaSet(component, "p"_hs, entt::meta_any{0.03}));

  EXPECT_DOUBLE_EQ(0.03, params.p);
  EXPECT_DOUBLE_EQ(0.03, abm::core::metaGet(component, "p"_hs).cast<double>());
  EXPECT_DOUBLE_EQ(0.05, params.q);
}

/// @brief metaGet и metaSet отвергают незарегистрированное поле.
TEST(Reflection, MetaGetAndMetaSetRejectUnknownField)
{
  abm::core::Traits<abm::components::BassParams>::reflect();

  abm::components::BassParams params{0.01, 0.05};
  entt::meta_any component = entt::forward_as_meta(params);

  EXPECT_FALSE(abm::core::metaGet(component, "z"_hs));
  EXPECT_FALSE(abm::core::metaSet(component, "z"_hs, entt::meta_any{0.1}));
  EXPECT_DOUBLE_EQ(0.01, params.p);
}

/// @brief emplace через дескриптор добавляет сущности компонент со значением по умолчанию.
TEST(Reflection, DescriptorEmplaceInsertsValueInitializedComponent)
{
  abm::core::registry reg;
  const abm::core::entity e = reg.create();

  abm::core::makeComponentDescriptor<abm::components::State>().emplace(reg, e);

  ASSERT_TRUE(reg.all_of<abm::components::State>(e));
  EXPECT_FALSE(reg.get<abm::components::State>(e).adopted);
}

} // namespace
