#include <cstddef>
#include <cstdint>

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

/// Компонент для проверки типизированного доступа ко всем поддерживаемым видам поля.
struct AccessProbe
{
  bool flag;            ///< Логическое поле.
  std::int32_t narrow;  ///< Узкое целое: проверяем усечение при записи.
  double real;          ///< Дробное поле.
}; // struct AccessProbe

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

    auto factory = entt::meta<ProbeParams>();
    registerField<ProbeParams, &ProbeParams::writable>(factory, "writable"_hs, FieldAccess::Write);
    registerField<ProbeParams, &ProbeParams::readOnly>(factory, "read_only"_hs, FieldAccess::Read);
  }
}; // struct Traits<ProbeParams>

/// Описание LazyProbe: поле без прав и без аксессоров.
template<>
struct Traits<LazyProbe>
{
  static void reflect()
  {
    using namespace entt::literals;

    entt::meta<LazyProbe>().data<&LazyProbe::value>("value"_hs);
  }
}; // struct Traits<LazyProbe>

/// Описание AccessProbe для мета-механизмов.
template<>
struct Traits<AccessProbe>
{
  static void reflect()
  {
    using namespace entt::literals;

    auto factory = entt::meta<AccessProbe>();
    registerField<AccessProbe, &AccessProbe::flag>(factory, "flag"_hs, FieldAccess::ReadWrite);
    registerField<AccessProbe, &AccessProbe::narrow>(factory, "narrow"_hs, FieldAccess::ReadWrite);
    registerField<AccessProbe, &AccessProbe::real>(factory, "real"_hs, FieldAccess::ReadWrite);
  }
}; // struct Traits<AccessProbe>

} // namespace abm::core

namespace
{

// отражение типа регистрирует мета-поля с доступом на чтение и запись.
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

// дескриптор компонента не регистрирует мету — её регистрирует владелец регистрации.
TEST(Reflection, ComponentDescriptorDoesNotRegisterMeta)
{
  const abm::core::ComponentDescriptor descriptor = abm::core::makeComponentDescriptor<LazyProbe>();

  EXPECT_EQ(entt::type_hash<LazyProbe>::value(), descriptor.id);
  EXPECT_FALSE(entt::resolve<LazyProbe>().data("value"_hs));

  abm::core::Traits<LazyProbe>::reflect();

  EXPECT_TRUE(entt::resolve<LazyProbe>().data("value"_hs));
}

// повторное отражение типа не меняет его дескриптор и регистрацию полей.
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

// поле без свойства доступа доступно только на чтение.
TEST(Reflection, FieldWithoutAccessPropIsReadOnly)
{
  abm::core::Traits<abm::components::State>::reflect();

  const entt::meta_data adopted = entt::resolve<abm::components::State>().data("adopted"_hs);

  ASSERT_TRUE(adopted);
  EXPECT_FALSE(abm::core::canWrite(adopted));
  EXPECT_TRUE(abm::core::canRead(adopted));
}

// поле с доступом write не читается, поле read_only не пишется.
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

// тип без рефлексии не виден в реестре EnTT.
TEST(Reflection, ComponentWithoutReflectionIsInvisible)
{
  const entt::meta_type neverReflected = entt::resolve<NeverReflected>();

  EXPECT_FALSE(neverReflected.data("x"_hs));

  std::size_t registered = 0;

  for(const auto& entry : entt::resolve())
    registered += static_cast<std::size_t>(entry.second == neverReflected);

  EXPECT_EQ(0u, registered);
}

// аксессоры читают и пишут поля всех поддерживаемых видов через экземпляр компонента.
TEST(Reflection, ProvidesTypedFieldAccess)
{
  abm::core::Traits<AccessProbe>::reflect();

  const entt::meta_type type = entt::resolve<AccessProbe>();
  AccessProbe probe{false, 0, 0.0};

  const abm::core::FieldAccessor flag = abm::core::accessorOf(type.data("flag"_hs));
  ASSERT_NE(nullptr, flag.read);
  ASSERT_NE(nullptr, flag.write);

  flag.write(&probe, std::int64_t{1});
  EXPECT_TRUE(probe.flag);
  EXPECT_EQ(abm::core::Value{true}, flag.read(&probe));

  const abm::core::FieldAccessor narrow = abm::core::accessorOf(type.data("narrow"_hs));
  ASSERT_NE(nullptr, narrow.write);

  narrow.write(&probe, 2.7);
  EXPECT_EQ(std::int32_t{2}, probe.narrow);
  EXPECT_EQ(abm::core::Value{std::int64_t{2}}, narrow.read(&probe));

  const abm::core::FieldAccessor real = abm::core::accessorOf(type.data("real"_hs));
  ASSERT_NE(nullptr, real.write);

  real.write(&probe, std::int64_t{3});
  EXPECT_DOUBLE_EQ(3.0, probe.real);
  EXPECT_EQ(abm::core::Value{3.0}, real.read(&probe));
}

// права поля ограничивают аксессоры, а поле без регистрации не имеет доступа.
TEST(Reflection, LimitsAccessByFieldRights)
{
  abm::core::Traits<ProbeParams>::reflect();
  abm::core::Traits<LazyProbe>::reflect();

  const entt::meta_type probe = entt::resolve<ProbeParams>();

  EXPECT_EQ(nullptr, abm::core::accessorOf(probe.data("writable"_hs)).read);
  EXPECT_NE(nullptr, abm::core::accessorOf(probe.data("writable"_hs)).write);
  EXPECT_NE(nullptr, abm::core::accessorOf(probe.data("read_only"_hs)).read);
  EXPECT_EQ(nullptr, abm::core::accessorOf(probe.data("read_only"_hs)).write);

  const abm::core::FieldAccessor lazy = abm::core::accessorOf(entt::resolve<LazyProbe>().data("value"_hs));
  EXPECT_EQ(nullptr, lazy.read);
  EXPECT_EQ(nullptr, lazy.write);
}

// emplace через дескриптор добавляет сущности компонент со значением по умолчанию.
TEST(Reflection, DescriptorEmplaceInsertsValueInitializedComponent)
{
  abm::core::registry reg;
  const abm::core::entity e = reg.create();

  abm::core::makeComponentDescriptor<abm::components::State>().emplace(reg, e);

  ASSERT_TRUE(reg.all_of<abm::components::State>(e));
  EXPECT_FALSE(reg.get<abm::components::State>(e).adopted);
}

} // namespace
