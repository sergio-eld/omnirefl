#include "expected_schemas.hpp"
#include "policy_model.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {

struct schema_case {
  std::string name;
  std::string expected;
  std::function<omni::compat::expected<std::string, std::string>()> render;
};

class protobuf_schema: public ::testing::TestWithParam<schema_case> {};

TEST_P(protobuf_schema, matches_the_expected_proto) {
  EXPECT_EQ(GetParam().expected, GetParam().render());
}

INSTANTIATE_TEST_SUITE_P(records,
  protobuf_schema,
  ::testing::Values(
    schema_case{"default_layout",
      expected_schemas::packet,
      [] {
        return omni::protobuf::render_proto(
          omni::type_t<wire_models::packet>{});
      }},
    schema_case{"configured_layout",
      expected_schemas::custom_packet,
      [] {
        return omni::protobuf::render_proto.tdm_select_policy(
          omni::fn::default_value<wire_models::custom_select_policy>{})(
          omni::type_t<wire_models::custom_packet>{});
      }},
    schema_case{"enum_names",
      expected_schemas::enum_names,
      [] {
        return omni::protobuf::render_proto.tdm_select_policy(
          omni::fn::default_value<wire_models::custom_select_policy>{})(
          omni::type_t<wire_models::alert>{});
      }},
    schema_case{"explicit_presence",
      expected_schemas::defaulted_record,
      [] {
        return omni::protobuf::render_proto.tdm_select_policy(
          omni::fn::default_value<wire_models::custom_select_policy>{})(
          omni::type_t<wire_models::defaulted_record>{});
      }}),
  [](const ::testing::TestParamInfo<schema_case> &info) {
    return info.param.name;
  });

struct numbered_record {
  int first;
  int second;
};

TEST(protobuf_policy, registered_numbers_are_shared_by_default_operations) {
  const std::string bytes{"\x88\x01\x04\x20\x05", 5};
  EXPECT_EQ(bytes, omni::protobuf::serialize(
    wire_models::registered_record{4, 5}));

  const auto result = omni::protobuf::deserialize(
    omni::type_t<wire_models::registered_record>{}, bytes);
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(4, result->first);
    EXPECT_EQ(5, result->second);
  }

  EXPECT_EQ("syntax = \"proto3\";\n\n"
    "message wire_models__registered_record {\n"
    "  int32 first = 17;\n"
    "  int32 second = 4;\n"
    "}\n", omni::protobuf::render_proto(
      omni::type_t<wire_models::registered_record>{}));
}

TEST(protobuf_policy, uses_one_layout_for_bytes_and_schema) {
  const auto write = omni::protobuf::serialize.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  const auto render = omni::protobuf::render_proto.tdm_select_policy(
    omni::fn::default_value<wire_models::custom_select_policy>{});
  const std::string expected_bytes{
    "\x88\x01\x07\x1a\x05\x0a\x01x\x48\x04"
    "\x22\x05\x0a\x01y\x48\x05"
    "\x2a\x0a\x0a\x01k\x12\x05\x0a\x01z\x48\x06"
    "\x32\x05\x0a\x01"
    "f"
    "\x48\x07",
    36};

  const auto source = wire_models::custom_sample();
  EXPECT_EQ(expected_bytes, write(source));
  const auto result =
    read(omni::type_t<wire_models::custom_packet>{}, expected_bytes);
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(7, result->id);
    EXPECT_EQ(0, result->hidden);
    EXPECT_EQ("x", result->nested.city);
    EXPECT_EQ(4, result->nested.count);
    EXPECT_EQ(1u, result->places.size());
    if (result->places.size() == 1) {
      EXPECT_EQ("y", result->places.front().city);
      EXPECT_EQ(5, result->places.front().count);
    }
    EXPECT_EQ(1u, result->routes.size());
    EXPECT_EQ(1u, result->routes.count("k"));
    if (result->routes.count("k")) {
      EXPECT_EQ("z", result->routes.at("k").city);
      EXPECT_EQ(6, result->routes.at("k").count);
    }
    EXPECT_TRUE(result->fallback);
    if (result->fallback) {
      EXPECT_EQ("f", result->fallback->city);
      EXPECT_EQ(7, result->fallback->count);
    }
  }
  const std::string expected_schema =
    "syntax = \"proto3\";\n\n"
    "message wire_models__custom_location {\n"
    "  string city = 1;\n"
    "  int32 count = 9;\n"
    "}\n"
    "message wire_models__custom_packet {\n"
    "  int32 packet_id = 17;\n"
    "  wire_models__custom_location nested = 3;\n"
    "  repeated wire_models__custom_location places = 4;\n"
    "  map<string, wire_models__custom_location> routes = 5;\n"
    "  optional wire_models__custom_location fallback = 6;\n"
    "}\n";
  EXPECT_EQ(expected_schema,
    render(omni::type_t<wire_models::custom_packet>{}));
  // The original binding still has declaration-order defaults.
  EXPECT_EQ((std::string{"\x08\x04\x10\x05", 4}),
    omni::protobuf::serialize(numbered_record{4, 5}));
}

struct replace_numbers {
  std::tuple<std::pair<std::string, std::int64_t>,
    std::pair<std::string, std::int64_t>>
    numbers;

  auto operator()(const std::tuple<> &) const
    -> std::tuple<std::pair<std::string, std::int64_t>,
      std::pair<std::string, std::int64_t>> {
    return this->numbers;
  }
};

struct number_selector {
  std::tuple<std::pair<std::string, std::int64_t>,
    std::pair<std::string, std::int64_t>>
    numbers;

  template <typename T>
  auto operator()(omni::type_t<T>) const
    -> decltype(omni::protobuf::message_policy.tdm_field_numbers(
      replace_numbers{this->numbers})) {
    return omni::protobuf::message_policy.tdm_field_numbers(
      replace_numbers{this->numbers});
  }
};

struct use_numbers {
  std::tuple<std::pair<std::string, std::int64_t>,
    std::pair<std::string, std::int64_t>>
    numbers;

  number_selector operator()(const omni::protobuf::select_policy_t &) const {
    return {this->numbers};
  }
};

struct invalid_numbers {
  std::string name; // Searchable test name for this invalid table.
  std::tuple<std::pair<std::string, std::int64_t>,
    std::pair<std::string, std::int64_t>>
    input; // Two canonical-name/number entries.
  std::string error; // Public diagnostic for the invalid configuration.
};

class protobuf_invalid_numbers:
    public testing::TestWithParam<invalid_numbers> {};

TEST_P(protobuf_invalid_numbers, rejects_the_layout_in_every_operation) {
  const auto &row = GetParam();
  const auto write =
    omni::protobuf::serialize.tdm_select_policy(use_numbers{row.input});
  const auto read =
    omni::protobuf::deserialize.tdm_select_policy(use_numbers{row.input});
  const auto render =
    omni::protobuf::render_proto.tdm_select_policy(use_numbers{row.input});
  const auto bytes = write(numbered_record{1, 2});
  const auto value = read(omni::type_t<numbered_record>{}, std::string{});
  const auto schema = render(omni::type_t<numbered_record>{});
  EXPECT_FALSE(bytes);
  if (!bytes) {
    EXPECT_EQ(row.error, bytes.error());
  }
  EXPECT_FALSE(value);
  if (!value) {
    EXPECT_EQ(row.error, value.error());
  }
  EXPECT_FALSE(schema);
  if (!schema) {
    EXPECT_EQ(row.error, schema.error());
  }
}

INSTANTIATE_TEST_SUITE_P(configuration,
  protobuf_invalid_numbers,
  testing::Values(invalid_numbers{"Zero",
                    {{"first", 0}, {"second", 2}},
                    "invalid protobuf field number"},
    invalid_numbers{"Negative",
      {{"first", -1}, {"second", 2}},
      "invalid protobuf field number"},
    invalid_numbers{"TooLarge",
      {{"first", 536870912}, {"second", 2}},
      "invalid protobuf field number"},
    invalid_numbers{"Reserved",
      {{"first", 19000}, {"second", 2}},
      "invalid protobuf field number"},
    invalid_numbers{"DuplicateNumber",
      {{"first", 2}, {"second", 2}},
      "duplicate protobuf field number"},
    invalid_numbers{"DuplicateName",
      {{"first", 1}, {"first", 2}},
      "duplicate protobuf field name"},
    invalid_numbers{"UnknownName",
      {{"missing", 1}, {"second", 2}},
      "unknown protobuf field name"}),
  [](const testing::TestParamInfo<invalid_numbers> &row) {
    return row.param.name;
  });

struct implicit_collision {
  auto operator()(const std::tuple<> &) const
    -> std::tuple<std::pair<std::string, unsigned>> {
    return {std::make_pair(std::string{"first"}, 2u)};
  }
};

struct collision_selector {
  template <typename T>
  auto operator()(omni::type_t<T>) const
    -> decltype(omni::protobuf::message_policy.tdm_field_numbers(
      implicit_collision{})) {
    return omni::protobuf::message_policy.tdm_field_numbers(
      implicit_collision{});
  }
};

TEST(protobuf_policy, rejects_collisions_with_implicit_numbers) {
  const auto write = omni::protobuf::serialize.tdm_select_policy(
    omni::fn::default_value<collision_selector>{});
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<collision_selector>{});
  const auto render = omni::protobuf::render_proto.tdm_select_policy(
    omni::fn::default_value<collision_selector>{});
  EXPECT_FALSE(write(numbered_record{}));
  EXPECT_FALSE(read(omni::type_t<numbered_record>{}, std::string{}));
  EXPECT_FALSE(render(omni::type_t<numbered_record>{}));
}

struct interval {
  int begin;
  int end;
};

struct schedule {
  interval window;
  std::vector<interval> alternatives;
  std::map<std::string, interval> named;
  omni::compat::optional<interval> fallback;
};

auto nonnegative(int v) -> omni::compat::expected<int, std::string> {
  if (v < 0)
    return omni::compat::unexpected<std::string>{"negative bound"};
  return v;
}

auto ordered(interval v) -> omni::compat::expected<interval, std::string> {
  if (v.end < v.begin)
    return omni::compat::unexpected<std::string>{"reversed interval"};
  return v;
}

const auto begin_key = OMNI_META_STRING("begin");
const auto end_key = OMNI_META_STRING("end");
const auto fallback_key = OMNI_META_STRING("fallback");

auto interval_checks(const std::tuple<> &)
  -> decltype(omni::mapping::validators_dict(
    std::make_pair(begin_key, &nonnegative),
    std::make_pair(end_key, &nonnegative))) {
  return omni::mapping::validators_dict(
    std::make_pair(begin_key, &nonnegative),
    std::make_pair(end_key, &nonnegative));
}

auto interval_finish(const omni::fn::identity &) -> decltype(&ordered) {
  return &ordered;
}

struct checked_record {
  template <typename Policy>
  auto operator()(const Policy &s) const
    -> decltype(s.tdm_validate_fields(interval_checks)
        .tdm_finalize(interval_finish)) {
    return s.tdm_validate_fields(interval_checks).tdm_finalize(interval_finish);
  }
};

struct checked_selector {
  template <typename T>
  constexpr auto operator()(omni::type_t<T> type) const
    -> decltype(omni::protobuf::select_policy(type)) {
    return omni::protobuf::select_policy(type);
  }

  auto operator()(omni::type_t<interval>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(checked_record{})) {
    return omni::protobuf::message_policy.tdm_record(checked_record{});
  }
};

TEST(protobuf_validation, checks_merged_singular_messages_after_all_fragments) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<checked_selector>{});
  // The first fragment alone is reversed: begin = 5, end = 0. The second
  // supplies end = 7, so validation must see the assembled {5, 7}.
  const auto result = read(omni::type_t<schedule>{},
    std::string{"\x0a\x02\x08\x05\x0a\x02\x10\x07", 8});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(5, result->window.begin);
    EXPECT_EQ(7, result->window.end);
    EXPECT_FALSE(result->fallback);
  }
}

TEST(protobuf_validation, validates_the_last_scalar_value) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<checked_selector>{});
  const auto result = read(omni::type_t<interval>{},
    std::string{"\x08\xff\xff\xff\xff\xff\xff\xff\xff\xff\x01"
                "\x08\x03\x10\x05",
      15});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(3, result->begin);
    EXPECT_EQ(5, result->end);
  }
  const auto rejected =
    read(omni::type_t<interval>{}, std::string{"\x08\x05\x10\x03", 4});
  EXPECT_FALSE(rejected);
  if (!rejected) {
    EXPECT_EQ("reversed interval", rejected.error());
  }
}

TEST(protobuf_validation, validates_only_the_winning_map_entry) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<checked_selector>{});
  const auto result = read(omni::type_t<schedule>{},
    std::string{"\x1a\x07\x0a\x01k\x12\x02\x08\x05"
                "\x1a\x09\x0a\x01k\x12\x04\x08\x02\x10\x07",
      20});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(1u, result->named.size());
    EXPECT_EQ(1u, result->named.count("k"));
    if (result->named.count("k")) {
      EXPECT_EQ(2, result->named.at("k").begin);
      EXPECT_EQ(7, result->named.at("k").end);
    }
  }
}

TEST(protobuf_validation, checks_each_repeated_message_independently) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<checked_selector>{});
  // Repeated messages are separate values; these fragments cannot repair
  // one another as occurrences of a singular embedded message could.
  const auto result = read(omni::type_t<schedule>{},
    std::string{"\x12\x02\x08\x05\x12\x02\x10\x07", 8});
  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("reversed interval", result.error());
  }
}

struct optional_check {
  auto operator()(omni::compat::optional<interval> value) const
    -> omni::compat::expected<omni::compat::optional<interval>, std::string> {
    if (!value)
      return omni::compat::unexpected<std::string>{"fallback is required"};
    return value;
  }
};

struct require_optional {
  auto operator()(const std::tuple<> &) const
    -> decltype(omni::mapping::validators_dict(
      std::make_pair(fallback_key, optional_check{}))) {
    return omni::mapping::validators_dict(
      std::make_pair(fallback_key, optional_check{}));
  }
};

struct schedule_record {
  template <typename Policy>
  auto operator()(const Policy &s) const
    -> decltype(s.tdm_validate_fields(require_optional{})) {
    return s.tdm_validate_fields(require_optional{});
  }
};

struct required_selector: checked_selector {
  using checked_selector::operator();

  auto operator()(omni::type_t<schedule>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(
      schedule_record{})) {
    return omni::protobuf::message_policy.tdm_record(schedule_record{});
  }
};

TEST(protobuf_validation,
  checks_absent_optionals_without_constructing_children) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<required_selector>{});
  const auto absent = read(omni::type_t<schedule>{}, std::string{});
  EXPECT_FALSE(absent);
  if (!absent) {
    EXPECT_EQ("fallback is required", absent.error());
  }
  const auto present =
    read(omni::type_t<schedule>{}, std::string{"\x22\x00", 2});
  EXPECT_TRUE(present);
  if (present) {
    EXPECT_TRUE(present->fallback);
    if (present->fallback) {
      EXPECT_EQ(0, present->fallback->begin);
      EXPECT_EQ(0, present->fallback->end);
    }
  }
}

struct fixed_record {
  const int version = 3;
  static const int cache = 99;
  int value = 0;
};

TEST(protobuf_policy, retains_nonassignable_defaults_and_excludes_statics) {
  EXPECT_EQ((std::string{"\x08\x03\x10\x00", 4}),
    omni::protobuf::serialize(fixed_record{}));
  const auto result = omni::protobuf::deserialize(omni::type_t<fixed_record>{},
    std::string{"\x08\x09\x10\x07", 4});
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(3, result->version);
    EXPECT_EQ(7, result->value);
  }
}

struct nested_collection {
  std::vector<std::vector<int>> values;
};

TEST(protobuf_representations, rejects_nested_repetitions) {
  EXPECT_FALSE(omni::protobuf::serialize(nested_collection{}));
  EXPECT_FALSE(omni::protobuf::deserialize(omni::type_t<nested_collection>{},
    std::string{}));
  EXPECT_FALSE(omni::protobuf::render_proto(omni::type_t<nested_collection>{}));
}

struct optional_collection {
  omni::compat::optional<std::vector<int>> values;
};

TEST(protobuf_representations, rejects_optional_collections) {
  EXPECT_FALSE(omni::protobuf::serialize(optional_collection{}));
  EXPECT_FALSE(omni::protobuf::deserialize(omni::type_t<optional_collection>{},
    std::string{}));
  EXPECT_FALSE(
    omni::protobuf::render_proto(omni::type_t<optional_collection>{}));
}

struct floating_key {
  std::map<double, int> values;
};

TEST(protobuf_representations, rejects_floating_map_keys) {
  EXPECT_FALSE(omni::protobuf::serialize(floating_key{}));
  EXPECT_FALSE(
    omni::protobuf::deserialize(omni::type_t<floating_key>{}, std::string{}));
  EXPECT_FALSE(omni::protobuf::render_proto(omni::type_t<floating_key>{}));
}

enum class oversized_enum : std::uint64_t { value = 2147483648ULL };
struct oversized_enumerator {
  oversized_enum value;
};

TEST(protobuf_representations, rejects_enumerators_outside_int32) {
  EXPECT_FALSE(omni::protobuf::serialize(oversized_enumerator{}));
  EXPECT_FALSE(omni::protobuf::deserialize(omni::type_t<oversized_enumerator>{},
    std::string{}));
  EXPECT_FALSE(
    omni::protobuf::render_proto(omni::type_t<oversized_enumerator>{}));
}

namespace schema_names {
namespace a {
struct b {
  int first;
};
} // namespace a
struct a__b {
  int second;
};
struct record {
  a::b first;
  a__b second;
};
} // namespace schema_names

TEST(protobuf_schema, rejects_colliding_cpp_type_names) {
  const auto schema =
    omni::protobuf::render_proto(omni::type_t<schema_names::record>{});
  EXPECT_FALSE(schema);
  if (!schema) {
    EXPECT_EQ("C++ types have the same protobuf schema name", schema.error());
  }
}

int seven() { return 7; }

struct nine_from_field {
  template <typename Meta>
  auto operator()(omni::data_member_meta_t<Meta>) const
    -> typename omni::data_member_meta_t<Meta>::type {
    return {9};
  }
};

const auto second_key = OMNI_META_STRING("second");
const auto count_key = OMNI_META_STRING("count");

struct number_defaults {
  auto operator()(const std::tuple<> &) const
    -> decltype(omni::mapping::defaults_dict(
      std::make_pair("first", &seven),
      std::make_pair(second_key, nine_from_field{}))) {
    return omni::mapping::defaults_dict(std::make_pair("first", &seven),
      std::make_pair(second_key, nine_from_field{}));
  }
};

struct count_default {
  auto operator()(const std::tuple<> &) const
    -> decltype(omni::mapping::defaults_dict(
      std::make_pair(count_key, nine_from_field{}))) {
    return omni::mapping::defaults_dict(
      std::make_pair(count_key, nine_from_field{}));
  }
};

struct record_defaults {
  template <typename Policy>
  auto operator()(const Policy &policy) const
    -> decltype(policy.tdm_defaults_by_name(number_defaults{})) {
    return policy.tdm_defaults_by_name(number_defaults{});
  }
};

struct location_defaults {
  template <typename Policy>
  auto operator()(const Policy &policy) const
    -> decltype(policy.tdm_defaults_by_name(count_default{})) {
    return policy.tdm_defaults_by_name(count_default{});
  }
};

struct default_selector {
  template <typename T>
  auto operator()(omni::type_t<T> type) const
    -> decltype(omni::protobuf::select_policy(type)) {
    return omni::protobuf::select_policy(type);
  }

  auto operator()(omni::type_t<numbered_record>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(record_defaults{})) {
    return omni::protobuf::message_policy.tdm_record(record_defaults{});
  }

  auto operator()(omni::type_t<wire_models::custom_location>) const
    -> decltype(omni::protobuf::message_policy.tdm_record(
      location_defaults{})) {
    return omni::protobuf::message_policy.tdm_record(location_defaults{});
  }
};

struct missing_fields {
  std::string name;
  std::string input;
  int first;
  int second;
};

using protobuf_defaults = testing::TestWithParam<missing_fields>;
TEST_P(protobuf_defaults, preserves_supplied_values) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<default_selector>{});
  const auto result = read(omni::type_t<numbered_record>{}, GetParam().input);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(GetParam().first, result->first);
    EXPECT_EQ(GetParam().second, result->second);
  }
}

INSTANTIATE_TEST_SUITE_P(fields, protobuf_defaults,
  testing::Values(missing_fields{"BothOmitted", {}, 7, 9},
    missing_fields{"FirstIsZero", std::string{"\x08\x00", 2}, 0, 9},
    missing_fields{"SecondIsZero", std::string{"\x10\x00", 2}, 7, 0}),
  [](const testing::TestParamInfo<missing_fields> &row) {
    return row.param.name;
  });

TEST(protobuf_defaults, uses_presence_after_merging_nested_messages) {
  const auto read = omni::protobuf::deserialize.tdm_select_policy(
    omni::fn::default_value<default_selector>{});
  const auto result = read(omni::type_t<wire_models::custom_packet>{},
    std::string{
      "\x1a\x03\x0a\x01x\x1a\x02\x10\x00" // nested: city, then count=0.
      "\x22\x03\x0a\x01p" // places: omitted count.
      "\x32\x03\x0a\x01" "f" // fallback: omitted count.
      "\x2a\x07\x0a\x01k\x12\x02\x10\x05" // routes[k]: count=5.
      "\x2a\x08\x0a\x01k\x12\x03\x0a\x01v", // winning entry omits count.
      38});

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;
  EXPECT_EQ("x", result->nested.city);
  EXPECT_EQ(0, result->nested.count);
  EXPECT_EQ(1u, result->places.size());
  if (result->places.size() == 1)
    EXPECT_EQ(9, result->places.front().count);
  EXPECT_TRUE(result->fallback);
  if (result->fallback)
    EXPECT_EQ(9, result->fallback->count);
  EXPECT_EQ(1u, result->routes.count("k"));
  if (result->routes.count("k")) {
    EXPECT_EQ("v", result->routes.at("k").city);
    EXPECT_EQ(9, result->routes.at("k").count);
  }
}

} // namespace
