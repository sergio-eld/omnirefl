/** Shared name overrides through public JSON/YAML mapping entry points. */
#include "json_match.hpp"

#include <omnirefl/extensions/expect.hpp>

#include <array>
#include <map>
#include <string>
#include <tuple>
#include <utility>

namespace name_override_models {

enum class status { idle, busy };

struct settings {
  int retry_count;
  status current_state;
};

const auto record_policy =
  omni::mapping::record_policy
    .tdm_name_overrides(omni::fn::constant(omni::mapping::names_dict(
      std::make_pair(OMNI_META_STRING("retry_count"),
        OMNI_META_STRING("retry-count")),
      std::make_pair(OMNI_META_STRING("current_state"),
        OMNI_META_STRING("state")))))
    .tdm_aliases_by_name(omni::fn::constant(
      std::make_tuple(std::make_pair(OMNI_META_STRING("retry_count"),
        std::make_tuple(OMNI_META_STRING("retries"))))))
    .tdm_defaults_by_name(omni::fn::constant(omni::mapping::defaults_dict(
      std::make_pair("retry_count", omni::fn::constant(3)))))
    .tdm_validate_fields(omni::fn::constant(omni::mapping::validators_dict(
      std::make_pair("retry_count", omni::fn::expect::non_negative))));

const auto enum_policy = omni::mapping::enum_policy
  .tdm_name_overrides(omni::fn::constant(omni::mapping::names_dict(
    std::make_pair(OMNI_META_STRING("busy"), OMNI_META_STRING("running")))))
  .tdm_aliases_by_name(omni::fn::constant(std::make_tuple(
    std::make_pair(OMNI_META_STRING("busy"),
      std::make_tuple(OMNI_META_STRING("working"),
        OMNI_META_STRING("busy"))))));

} // namespace name_override_models

namespace name_override_models {

// C++11 selectors return the concrete built-in mappings, retaining their
// representation information for enum keys and untagged alternatives.
struct select_read {
  OMNI_CONSTRAINED_TEMPLATE((typename Path),
    (omni::ryml::is_schema_path<Path>::value))
  auto operator()(Path, omni::type_t<settings>) const
    -> decltype(omni::ryml::reflected_scope::map_object_node.tdm_policy(
      omni::fn::constant(record_policy))) {
    return omni::ryml::reflected_scope::map_object_node.tdm_policy(
      omni::fn::constant(record_policy));
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Path),
    (omni::ryml::is_schema_path<Path>::value))
  auto operator()(Path, omni::type_t<status>) const
    -> decltype(omni::ryml::reflected_scope::map_node_to_enum.tdm_policy(
      omni::fn::constant(enum_policy))) {
    return omni::ryml::reflected_scope::map_node_to_enum.tdm_policy(
      omni::fn::constant(enum_policy));
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Path, typename T),
    (omni::ryml::is_schema_path<Path>::value
      && !std::is_same<T, settings>::value && !std::is_same<T, status>::value))
  auto operator()(Path path, omni::type_t<T> type) const
    -> decltype(omni::ryml::reflected_scope::fn::mapping_to_type(path, type)) {
    return omni::ryml::reflected_scope::fn::mapping_to_type(path, type);
  }
};

struct select_write {
  OMNI_CONSTRAINED_TEMPLATE((typename Path),
    (omni::ryml::is_schema_path<Path>::value))
  auto operator()(Path, omni::type_t<settings>) const
    -> decltype(omni::ryml::reflected_scope::map_record.tdm_policy(
      omni::fn::constant(record_policy))) {
    return omni::ryml::reflected_scope::map_record.tdm_policy(
      omni::fn::constant(record_policy));
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Path),
    (omni::ryml::is_schema_path<Path>::value))
  auto operator()(Path, omni::type_t<status>) const
    -> decltype(omni::ryml::reflected_scope::map_enum.tdm_policy(
      omni::fn::constant(enum_policy))) {
    return omni::ryml::reflected_scope::map_enum.tdm_policy(
      omni::fn::constant(enum_policy));
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Path, typename T),
    (omni::ryml::is_schema_path<Path>::value
      && !std::is_same<T, settings>::value && !std::is_same<T, status>::value))
  auto operator()(Path path, omni::type_t<T> type) const
    -> decltype(omni::ryml::reflected_scope::fn::mapping_from_type(path,
      type)) {
    return omni::ryml::reflected_scope::fn::mapping_from_type(path, type);
  }
};

const auto deserialize = omni::ryml::deserialize.tdm_select_mapping(
  omni::fn::default_value<select_read>{});
const auto as_json = omni::ryml::as_json.tdm_select_mapping(
  omni::fn::default_value<select_write>{});

} // namespace name_override_models

namespace name_override_tests {

using name_override_models::settings;
using name_override_models::deserialize;
using name_override_models::as_json;
using name_override_models::status;

TEST(name_overrides, writes_replacement_names) {
  EXPECT_TRUE(serialization_test::matches_json(
    R"({"retry-count": 7, "state": "running"})",
    as_json(settings{7, status::busy})));
}

struct read_case {
  std::string name;
  std::string document;
  omni::compat::optional<settings> expected;
  std::string diagnostic;
};

struct name_override_read: testing::TestWithParam<read_case> {};

TEST_P(name_override_read, uses_external_names_and_cpp_policy_keys) {
  const auto &c = GetParam();
  const auto result = deserialize(omni::type_t<settings>{}, c.document);

  EXPECT_EQ(bool(c.expected), bool(result.value));
  EXPECT_EQ(c.diagnostic, result.diagnostics);
  if (c.expected && result.value) {
    EXPECT_EQ(c.expected->retry_count, result.value->retry_count);
    EXPECT_EQ(c.expected->current_state, result.value->current_state);
  }
}

INSTANTIATE_TEST_SUITE_P(documents,
  name_override_read,
  testing::Values(
    read_case{"canonical",
      R"({"retry-count": 7, "state": "running"})",
      settings{7, status::busy},
      ""},
    read_case{"aliases",
      R"({"retries": 4, "state": "working"})",
      settings{4, status::busy},
      ""},
    read_case{"explicit_cpp_alias",
      R"({"retry-count": 7, "state": "busy"})",
      settings{7, status::busy},
      ""},
    read_case{"canonical_precedence",
      R"({"retries": "bad", "retry-count": 5, "state": "running"})",
      settings{5, status::busy},
      ""},
    read_case{"default", R"({"state": "idle"})", settings{3, status::idle}, ""},
    read_case{"missing_field",
      "{}",
      omni::compat::nullopt,
      "/state: missing field"},
    read_case{"retired_cpp_name",
      R"({"current_state": "idle"})",
      omni::compat::nullopt,
      "/current_state: unknown field"},
    read_case{"invalid_canonical",
      R"({"retries": 5, "retry-count": "bad", "state": "idle"})",
      omni::compat::nullopt,
      "/retry-count: expected integer, found scalar"},
    read_case{"validator_cpp_key",
      R"({"retry-count": -1, "state": "idle"})",
      omni::compat::nullopt,
      "/retry-count: \"-1\" is out of range"}),
  [](
    const testing::TestParamInfo<read_case> &info) { return info.param.name; });

TEST(name_overrides, enum_object_keys) {
  const std::map<status, int> source{{status::busy, 7}};
  EXPECT_TRUE(
    serialization_test::matches_json(R"({"running": 7})", as_json(source)));

  const auto result =
    deserialize(omni::type_t<std::map<status, int>>{}, R"({"running": 7})");
  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ(source, *result.value);
}

TEST(name_overrides, enum_string_alternative) {
  using choice = omni::compat::variant<status, std::string>;
  const auto result = deserialize(omni::type_t<choice>{}, R"("running")");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value) {
    EXPECT_EQ(choice{status::busy}, *result.value);
    EXPECT_TRUE(
      serialization_test::matches_json(R"("running")", as_json(*result.value)));
  }
}

TEST(name_overrides, completes_enum_alias_checks_with_declared_names) {
  const auto aliases = std::make_tuple(std::make_pair(OMNI_META_STRING("idle"),
    std::make_tuple(OMNI_META_STRING("busy"))));
  const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));

  // The policy alone does not know that busy is another enumerator.
  const std::array<omni::compat::string_view, 2> names{{"idle", "busy"}};
  EXPECT_FALSE(omni::mapping::valid_enum_policy(names, policy));

  // Overriding that primary name makes busy available as an alias for idle.
  const auto renamed = policy.tdm_name_overrides(omni::fn::constant(
    omni::mapping::names_dict(std::make_pair(OMNI_META_STRING("busy"),
      OMNI_META_STRING("running")))));
  EXPECT_TRUE(omni::mapping::valid_enum_policy(names, renamed));
}

TEST(name_overrides, rejects_colliding_and_unknown_policy_names) {
  const std::array<omni::compat::string_view, 2> names{{"first", "second"}};
  const auto collision =
    omni::mapping::record_policy.tdm_name_overrides(omni::fn::constant(
      omni::mapping::names_dict(std::make_pair(OMNI_META_STRING("first"),
        OMNI_META_STRING("second")))));
  const auto unknown =
    omni::mapping::record_policy.tdm_name_overrides(omni::fn::constant(
      omni::mapping::names_dict(std::make_pair(OMNI_META_STRING("missing"),
        OMNI_META_STRING("name")))));

  EXPECT_FALSE(omni::mapping::valid_record_policy(names, collision));
  EXPECT_FALSE(omni::mapping::valid_record_policy(names, unknown));

  // A table's own alias/name overlap is now rejected at policy instantiation;
  // see negative/overlapping_enum_aliases.cpp. Unknown keys still need binding.
  const std::array<omni::compat::string_view, 2> enum_names{{"idle", "busy"}};
  const auto unknown_enum_alias = omni::mapping::enum_policy
    .tdm_aliases_by_name(omni::fn::constant(std::make_tuple(
      std::make_pair(OMNI_META_STRING("missing"),
        std::make_tuple(OMNI_META_STRING("working"))))));
  EXPECT_FALSE(omni::mapping::valid_enum_policy(
    enum_names, unknown_enum_alias));
}

} // namespace name_override_tests
