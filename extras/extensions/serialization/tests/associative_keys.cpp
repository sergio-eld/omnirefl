#include "json_match.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <map>
#include <string>
#include <tuple>

namespace {

TEST(associative_keys, string_names_and_values) {
  const std::map<std::string, std::string> expected{{"host", "localhost"}};
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<std::string, std::string>>{},
    R"({"host":"localhost"})");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ(expected, *result.value);

  EXPECT_TRUE(serialization_test::matches_json(
    R"({"host":"localhost"})", omni::ryml::as_json(expected)));
}

// JSON names remain strings; integer values remain JSON numbers.
TEST(associative_keys, integer_names_and_values) {
  const std::map<int, int> expected{{-12, 3}, {42, 7}};
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<int, int>>{}, R"({"-12":3,"42":7})");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ(expected, *result.value);

  EXPECT_TRUE(serialization_test::matches_json(
    R"({"-12":3,"42":7})", omni::ryml::as_json(expected)));
}

// YAML permits unquoted integer keys and Boolean values. Decoding the key
// text does not require turning either scalar into a quoted string first.
TEST(associative_keys, yaml_integer_keys_and_boolean_values) {
  const std::map<int, bool> expected{{-12, false}, {42, true}};
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<int, bool>>{}, "-12: false\n42: true\n");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ(expected, *result.value);

  EXPECT_TRUE(serialization_test::matches_json(
    R"({"-12":false,"42":true})", omni::ryml::as_yaml(expected)));
}

// The string-key adapter retains the spelling of an unquoted YAML Boolean key.
TEST(associative_keys, yaml_boolean_keys_as_text) {
  const std::map<std::string, int> expected{{"false", 3}, {"true", 7}};
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<std::string, int>>{}, "false: 3\ntrue: 7\n");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ(expected, *result.value);
}

// Boolean keys accept YAML scalar spelling; JSON output still quotes names.
TEST(associative_keys, yaml_boolean_keys) {
  const std::map<bool, int> expected{{false, 3}, {true, 7}};
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<bool, int>>{}, "false: 3\ntrue: 7\n");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ(expected, *result.value);

  const auto json = omni::ryml::as_json(expected);
  EXPECT_TRUE(serialization_test::matches_json(R"({"false":3,"true":7})",
    json));
  const auto roundtrip = omni::ryml::deserialize(
    omni::type_t<std::map<bool, int>>{}, json);

  EXPECT_TRUE(roundtrip.value) << roundtrip.diagnostics;
  if (roundtrip.value)
    EXPECT_EQ(expected, *roundtrip.value);
}

TEST(associative_keys, rejects_invalid_boolean_keys) {
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<bool, int>>{}, "maybe: 7\n");

  EXPECT_FALSE(result.value);
  EXPECT_EQ("/maybe: \"maybe\" is not a boolean", result.diagnostics);
}

enum class region { east, west };
struct endpoint { int port; };

// Both the enum and the mapped record must be discovered from the root map.
TEST(associative_keys, enum_names_with_record_values) {
  const auto result = omni::ryml::deserialize(
    omni::type_t<std::map<region, endpoint>>{}, R"({"west":{"port":8080}})");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value) {
    EXPECT_EQ(1U, result.value->size());
    const auto found = result.value->find(region::west);
    EXPECT_NE(result.value->end(), found);
    if (result.value->end() != found)
      EXPECT_EQ(8080, found->second.port);

    EXPECT_TRUE(serialization_test::matches_json(
      R"({"west":{"port":8080}})", omni::ryml::as_json(*result.value)));
  }

  EXPECT_EQ("{}", omni::ryml::as_json(std::map<region, endpoint>{}));
}

TEST(associative_keys, enum_keys_use_the_selected_readers_aliases) {
  const auto mapping =
    omni::ryml::reflected_scope::map_node_to_enum.fru_policy(omni::fn::over(
      [](omni::mapping::enum_policy_t<> policy,
        const omni::ryml::reflected_scope::map_node_to_enum_t<> &) {
        return policy.fru_aliases_by_name(
          std::make_tuple(std::make_pair(OMNI_META_STRING("west"),
            std::make_tuple(OMNI_META_STRING("western")))));
      }));
  const auto deserialize = omni::ryml::deserialize.fru_select_mapping(
    serialization_test::select_mapping<region, decltype(mapping)>{mapping});
  const auto value = deserialize(omni::type_t<region>{}, R"("western")");
  const auto keys = deserialize(omni::type_t<std::map<region, int>>{},
    R"({"western":7})");

  EXPECT_TRUE(value.value) << value.diagnostics;
  if (value.value)
    EXPECT_EQ(region::west, *value.value);

  EXPECT_TRUE(keys.value) << keys.diagnostics;
  if (keys.value) {
    EXPECT_EQ((std::map<region, int>{{region::west, 7}}), *keys.value);
    EXPECT_TRUE(serialization_test::matches_json(
      R"({"west":7})", omni::ryml::as_json(*keys.value)));
  }
}

struct invalid_integer_key {
  std::string name;
  std::string key;
  omni::json::issue_code reason;
};

class invalid_integer_keys:
    public testing::TestWithParam<invalid_integer_key> {};

TEST_P(invalid_integer_keys, reports_the_original_document_key) {
  const auto &c = GetParam();
  const auto result = serialization_test::deserialize(
    omni::type_t<std::map<int, int>>{}, "{\"" + c.key + "\":7}");

  EXPECT_FALSE(result.value);
  EXPECT_EQ(1U, result.diagnostics.issues.size());
  if (!result.diagnostics.issues.empty())
    EXPECT_EQ(c.reason, result.diagnostics.issues.front().reason);

  EXPECT_NE(std::string::npos,
    result.diagnostics.message.find("/" + c.key + ": \"" + c.key + "\" "));
}

INSTANTIATE_TEST_SUITE_P(associative_keys, invalid_integer_keys,
  testing::Values(
    invalid_integer_key{"partial_number", "7x",
      omni::json::issue_code::invalid_scalar},
    invalid_integer_key{"overflow",
      std::to_string((std::numeric_limits<int>::max)()) + "0",
      omni::json::issue_code::out_of_range}),
  [](const testing::TestParamInfo<invalid_integer_key> &info) {
    return info.param.name;
  });

TEST(associative_keys, rejects_unknown_enum_names) {
  const auto result = serialization_test::deserialize(
    omni::type_t<std::map<region, int>>{}, R"({"donkey":7})");

  EXPECT_FALSE(result.value);
  EXPECT_EQ(1U, result.diagnostics.issues.size());
  if (!result.diagnostics.issues.empty())
    EXPECT_EQ(omni::json::issue_code::unknown_enum_value,
      result.diagnostics.issues.front().reason);

  EXPECT_EQ("/donkey: \"donkey\" is not a recognized value",
    result.diagnostics.message);
}

// Different spellings can decode to the same key. Existing duplicate policy
// still controls the destination, rather than silently dropping an entry.
TEST(associative_keys, decoded_key_collisions_follow_duplicate_policy) {
  const auto rejected = serialization_test::deserialize(
    omni::type_t<std::map<int, int>>{}, R"({"1":3,"01":7})");

  EXPECT_FALSE(rejected.value);
  EXPECT_EQ(1U, rejected.diagnostics.issues.size());
  if (!rejected.diagnostics.issues.empty())
    EXPECT_EQ(omni::json::issue_code::duplicate_field,
      rejected.diagnostics.issues.front().reason);

  const auto deserialize = omni::ryml::deserialize.fru_config(omni::fn::over(
    [](omni::ryml::config_t<> options, const omni::ryml::deserialize_t<> &) {
      options.error_policy.duplicates = omni::json::duplicate_policy::last;
      return options;
    }));
  const auto replaced = deserialize(omni::type_t<std::map<int, int>>{},
    R"({"1":3,"01":7})");

  EXPECT_TRUE(replaced.value) << replaced.diagnostics;
  if (replaced.value)
    EXPECT_EQ((std::map<int, int>{{1, 7}}), *replaced.value);
}

// Deferred gaps (examples intentionally do not compile or run):
// REFACTORME: [high] Define ownership of custom key-text conversion when schema
// rendering is introduced; these built-in conversions are mapper-local ad hocs.
//   struct user_id { int value; };
//   deserialize(type<std::map<user_id, int>>, R"({"42":7})");
// TODO: [medium] Define YAML-specific key semantics beyond scalar text:
//   deserialize(type<std::map<std::vector<int>, int>>, "? [1, 2]\n: 7");

} // namespace
