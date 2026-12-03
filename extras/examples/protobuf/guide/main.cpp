/** Executable guide to the experimental Protobuf mapping example.
 * Examples use C++20; the implementation supports C++11 and later.
 * The example interface may change before promotion to an extension.
 * Search for TEST(suite, topic), or use --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.round_trip_record - records, nested messages, sequences, and maps
 *   basics.mapping_result - complete values or owned error messages
 *   basics.render_schema - generate the matching proto3 declarations
 * Advanced
 *   advanced.registered_field_numbers - one registration for wire and schema
 *   advanced.shared_policy - filtering and explicit IDs shared by all paths
 *   advanced.designated_configuration - bind the same per-type selector
 *   advanced.wire_occurrences - unknown fields and last singular occurrence
 *   advanced.missing_field_defaults - fallback values before validation
 *   advanced.field_validation - value checks with expected-returning functions
 *   advanced.record_validation - nested finalization after message merging
 *
 * Limitations
 * Groups, extensions, oneofs, zig-zag sint types, and distinct bytes fields
 * are not implemented. Custom byte representations need an explicit schema
 * contract. UTF-8 and narrow C++ integer range checks remain incomplete.
 * Enums require a fixed underlying type: `enum class` or an explicit `: type`.
 * Diagnostics-bearing validators need a shared reporting contract; only
 * expected-returning validators are currently accepted. Standard proto3 does
 * not encode these runtime predicates as field options.
 * Collections inside collections/optionals require wrapper records, e.g.
 * struct readings { std::vector<int> values; }; rather than
 * optional<vector<int>>. Deleted field numbers cannot yet be reserved.
 * Schema field names must be valid protobuf identifiers without JSON-name
 * collisions; enum-value names must not collide with other declarations.
 * Nonempty collection initializers currently participate in wire merging.
 */

#include <omnirefl/extensions/expect.hpp>
#include <omnirefl/protobuf.hpp>

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about GTest conditionals inside unbraced assertion guards.
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-else"
#endif

namespace models {

struct location {
  std::string city;
  int count;

  bool operator==(const location &) const = default;
};

struct packet {
  int id;
  std::string title;
  location origin;
  std::vector<int> samples;
  std::map<std::string, int> scores;

  bool operator==(const packet &) const = default;
};

struct counter {
  int value;
};

} // namespace models

/** `serialize` returns owned wire bytes; `deserialize` requests a C++ type.
 * The outer record's metadata discovers its nested record dependencies.
 * Default field numbers follow accessible non-static data-member order.
 * Reordering declarations changes that contract; see `advanced.shared_policy`
 * for explicit IDs. Neither operation needs Google's protobuf runtime. */
TEST(basics, round_trip_record) {
  const models::packet source{
    .id = 7,
    .title = "gateway",
    .origin = {.city = "Oslo", .count = 4},
    .samples = {1, -2, 300},
    .scores = {{"alpha", 7}, {"beta", -1}},
  };

  const auto bytes = omni::protobuf::serialize(source);
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  const auto result =
    omni::protobuf::deserialize(omni::type<models::packet>, *bytes);
  // Before C++14: omni::type_t<models::packet>{}.
  EXPECT_EQ(source, result);
}

/** `serialize`, `deserialize`, and `render_proto` return `compat::expected`:
 * either a complete result or an owned `std::string` error. Deserialization
 * borrows its input only during the call. An empty message is valid; absent
 * members retain their value-initialized C++ defaults. */
TEST(basics, mapping_result) {
  const auto empty =
    omni::protobuf::deserialize(omni::type<models::packet>, std::string{});
  const auto invalid = omni::protobuf::deserialize(omni::type<models::packet>,
    std::string{"\x08\x80", 2});

  EXPECT_EQ(models::packet{}, empty);
  EXPECT_FALSE(invalid);
  if (!invalid)
    EXPECT_EQ("truncated varint", invalid.error());
}

/** `render_proto` produces the proto3 declarations for the same mapping.
 * Invalid configuration or an unsupported representation returns an error. */
TEST(basics, render_schema) {
  const auto schema = omni::protobuf::render_proto(omni::type<models::packet>);

  EXPECT_EQ(R"(syntax = "proto3";

message models__location {
  string city = 1;
  int32 count = 2;
}
message models__packet {
  int32 id = 1;
  string title = 2;
  models__location origin = 3;
  repeated int32 samples = 4;
  map<string, int32> scores = 5;
}
)",
    schema);
}

namespace registered_numbers {

struct counter {
  int value;
};

} // namespace registered_numbers

// One canonical-name table configures the default wire and schema operations.
template <>
inline constexpr auto
  omni::protobuf::cp::field_numbers<registered_numbers::counter> =
    omni::protobuf::field_numbers_dict(std::pair{"value", 17u});

/** Register field numbers once with `cp::field_numbers<Record>`.
 * Without a registration, numbering follows accessible non-static member
 * order. Use an inline specialization in C++17+ headers. C++11/14 headers
 * specialize the `cp::field_numbers_t<Record>` nullary callable instead.
 * Use canonical C++ names as keys. */
TEST(advanced, registered_field_numbers) {
  const std::string bytes{"\x88\x01\x07", 3};
  EXPECT_EQ(bytes, omni::protobuf::serialize(registered_numbers::counter{7}));
  const auto result = omni::protobuf::deserialize(
    omni::type<registered_numbers::counter>, bytes);

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(7, result->value);

  EXPECT_EQ("syntax = \"proto3\";\n\n"
    "message registered_numbers__counter {\n"
    "  int32 value = 17;\n"
    "}\n", omni::protobuf::render_proto(
      omni::type<registered_numbers::counter>));
}

namespace public_view {

using namespace std::string_view_literals;

struct profile {
  unsigned id;
  std::string name;
  std::string token;
};

namespace reflected_scope {

constexpr auto public_fields = //
  [](omni::data_member_meta auto field) {
    return std::bool_constant<std::string_view{field.name()} != "token">{};
  };

} // namespace reflected_scope

constexpr omni::protobuf::message_policy_t profile_policy{
  .record = omni::mapping::record_policy_t{
    .filter_fields = reflected_scope::public_fields},
  .field_numbers = omni::protobuf::field_numbers_dict(std::pair{"id"sv, 17u})};

constexpr auto select_policy = []<typename T>(omni::type_t<T>) {
  if constexpr (std::is_same_v<T, profile>)
    return profile_policy;
  else
    return omni::protobuf::select_policy(omni::type<T>);
};

} // namespace public_view

/** `.select_policy` is a callable member selecting a `message_policy_t` for
 * each record type, including records reached through nested containers.
 * The default looks up `cp::field_numbers<Record>`; unconfigured fields use
 * accessible non-static data-member order, starting at one. `.record` is the
 * shared `mapping::record_policy_t`; `.field_numbers` is protobuf-specific.
 *
 * Reuse the selector across wire reading, writing, and schema generation.
 * Filtering leaves gaps; numbering uses canonical C++ names, not aliases.
 * The C++11 example in `tests/policy_model.hpp` delegates unmatched types to
 * `select_policy` without inheriting from the default selector. */
TEST(advanced, shared_policy) {
  const auto serialize = omni::protobuf::serialize.tdm_select_policy(
    [](auto) { return public_view::select_policy; });
  const auto deserialize = omni::protobuf::deserialize.tdm_select_policy(
    [](auto) { return public_view::select_policy; });
  const auto render_proto = omni::protobuf::render_proto.tdm_select_policy(
    [](auto) { return public_view::select_policy; });
  const public_view::profile source{.id = 7,
    .name = "Ada",
    .token = "not-public"};

  const auto bytes = serialize(source);
  EXPECT_EQ((std::string{"\x88\x01\x07\x12\x03" "Ada", 8}), bytes);
  if (!bytes)
    return;
  const auto result = deserialize(omni::type<public_view::profile>, *bytes);
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(7u, result->id);
    EXPECT_EQ("Ada", result->name);
    EXPECT_TRUE(result->token.empty());
  }
  EXPECT_EQ(R"(syntax = "proto3";

message public_view__profile {
  uint32 id = 17;
  string name = 2;
}
)",
    render_proto(omni::type<public_view::profile>));
}

/** C++20 designated initialization binds the same selector directly.
 * `.tdm_select_policy` is the functional-update form across C++11 and later. */
TEST(advanced, designated_configuration) {
  constexpr omni::protobuf::serialize_t serialize{
    .select_policy = public_view::select_policy};
  constexpr omni::protobuf::deserialize_t deserialize{
    .select_policy = public_view::select_policy};
  constexpr omni::protobuf::render_proto_t render_proto{
    .select_policy = public_view::select_policy};
  const auto bytes =
    serialize(public_view::profile{.id = 9, .name = "Eve", .token = "private"});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  const auto result = deserialize(omni::type<public_view::profile>, *bytes);
  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(9u, result->id);
    EXPECT_EQ("Eve", result->name);
    EXPECT_TRUE(result->token.empty());
  }
  EXPECT_TRUE(render_proto(omni::type<public_view::profile>));
}

/** Unknown fields are skipped; the last singular scalar occurrence wins. */
TEST(advanced, wire_occurrences) {
  // Field 1 = 7, unknown field 2 = 42, then field 1 = 9.
  const auto result = omni::protobuf::deserialize(omni::type<models::counter>,
    std::string{"\x08\x07\x10\x2a\x08\x09", 6});

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(9, result->value);
}

/** `.record.defaults_by_name` supplies values only for omitted fields.
 * Producers take no arguments or receive field metadata. Defaults are applied
 * after message fragments merge and before validation; an explicit invalid
 * value still fails. Custom defaults are C++ behavior, not proto3 options. */
TEST(advanced, missing_field_defaults) {
  using namespace std::string_view_literals;
  const omni::mapping::record_policy_t policy{
    .validate_fields = omni::mapping::validators_dict(
      std::pair{"value"sv, omni::fn::expect::min(1)}),
    .defaults_by_name = omni::mapping::defaults_dict(
      std::pair{"value"sv, [] { return 7; }})};
  const omni::protobuf::deserialize_t read{
    .select_policy = [policy]<typename T>(omni::type_t<T> type) {
      if constexpr (type == omni::type<models::counter>) {
        // This update also works with incomplete aggregate deduction support.
        return omni::protobuf::message_policy.tdm_record(
          [policy](omni::mapping::record_policy_like auto /*previous*/) {
            return policy;
          });
      } else
        return omni::protobuf::select_policy(type);
    }};

  const auto omitted = read(omni::type<models::counter>, std::string{});
  const auto supplied = read(omni::type<models::counter>,
    std::string{"\x08\x00", 2});

  EXPECT_TRUE(omitted);
  if (omitted)
    EXPECT_EQ(7, omitted->value);
  EXPECT_FALSE(supplied);
  if (!supplied)
    EXPECT_EQ("value does not satisfy constraints", supplied.error());
}

namespace validation {

using namespace std::string_view_literals;

struct date_range {
  int begin;
  int end;

  bool operator==(const date_range &) const = default;
};

struct schedule {
  date_range primary;
  std::vector<date_range> alternatives;
  omni::compat::optional<date_range> fallback;

  bool operator==(const schedule &) const = default;
};

auto ordered(date_range v)
  -> omni::compat::expected<date_range, std::string_view> {
  if (v.end < v.begin)
    return omni::compat::unexpected{"end precedes begin"sv};
  return v;
}

constexpr auto select_policy = []<typename T>(omni::type_t<T>) {
  if constexpr (std::is_same_v<T, date_range>) {
    return omni::protobuf::message_policy.tdm_record(
      [](omni::mapping::record_policy_like auto s) {
        return s
          .tdm_validate_fields([](auto /*previous*/) {
            return omni::mapping::validators_dict(
              std::pair{"begin"sv, omni::fn::expect::non_negative},
              std::pair{"end"sv, omni::fn::expect::non_negative});
          })
          .tdm_finalize([](auto) { return ordered; });
      });
  } else {
    return omni::protobuf::select_policy(omni::type<T>);
  }
};

} // namespace validation

/** The shared policy's `.validate_fields` associates canonical names with
 * value-preserving checks, such as `fn::expect::non_negative` below. Each
 * returns `expected<T, Error>`; shared expectation failures and string-like
 * errors become owned mapping errors. Field checks also see omitted
 * defaults, including absent optionals. Nested optionals are traversed only
 * when present. Serialization does not run deserialization validators. */
TEST(advanced, field_validation) {
  const auto deserialize = omni::protobuf::deserialize.tdm_select_policy(
    [](auto) { return validation::select_policy; });
  const auto bytes =
    omni::protobuf::serialize(validation::date_range{.begin = -1, .end = 4});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  const auto result = deserialize(omni::type<validation::date_range>, *bytes);
  EXPECT_FALSE(result);
  if (!result)
    EXPECT_EQ("value does not satisfy constraints", result.error());
}

/** `.finalize` checks relationships within a completed record after its child
 * and field checks succeed. Decoding and protobuf merging finish first, so an
 * early occurrence cannot fail validation if a later occurrence replaces it.
 * A failed nested record stops the validation pass before parent finalization.
 * These runtime checks are not inferred as `.proto` options. */
TEST(advanced, record_validation) {
  const auto deserialize = omni::protobuf::deserialize.tdm_select_policy(
    [](auto) { return validation::select_policy; });
  const validation::schedule source{
    .primary = {.begin = 2, .end = 7},
    .alternatives = {{.begin = 1, .end = 4}},
    .fallback = {},
  };
  const auto bytes = omni::protobuf::serialize(source);
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  EXPECT_EQ(source, deserialize(omni::type<validation::schedule>, *bytes));

  const auto reversed = omni::protobuf::serialize(validation::schedule{
    .primary = {.begin = 5, .end = 2},
    .alternatives = {},
    .fallback = {},
  });
  EXPECT_TRUE(reversed);
  if (!reversed)
    return;
  const auto result = deserialize(omni::type<validation::schedule>, *reversed);
  EXPECT_FALSE(result);
  if (!result)
    EXPECT_EQ("end precedes begin", result.error());
}

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
