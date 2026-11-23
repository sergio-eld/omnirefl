/** Executable Protobuf mapping guide.
 * Examples use C++20; the public interface supports C++11 and later.
 * Search for TEST(suite, topic), or use --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.round_trip_record - records, nested messages, sequences, and maps
 *   basics.mapping_result - complete values or owned error messages
 *   basics.render_schema - generate the matching proto3 declarations
 * Advanced
 *   advanced.shared_strategy - filtering and explicit IDs shared by all paths
 *   advanced.designated_configuration - bind the same per-type selector
 *   advanced.wire_occurrences - unknown, repeated, and singular wire fields
 *   advanced.field_validation - value checks with expected-returning functions
 *   advanced.record_validation - nested finalization after message merging
 *
 * Limitations
 * Groups, extensions, oneofs, zig-zag sint types, and distinct bytes fields
 * are not implemented. Custom byte representations need an explicit schema
 * contract. UTF-8 and narrow C++ integer range checks remain incomplete.
 * Diagnostics-bearing validators need a shared reporting contract; only
 * expected-returning validators are currently accepted. Standard proto3 does
 * not encode these runtime predicates as field options.
 * Collections inside collections/optionals require wrapper records, e.g.
 * struct readings { std::vector<int> values; }; rather than
 * optional<vector<int>>. Deleted field numbers cannot yet be reserved.
 * Schema field names must be valid protobuf identifiers without JSON-name
 * collisions; enum-value names must not collide with other declarations.
 */

#include <omnirefl/protobuf.hpp>

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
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
 * Reordering declarations changes that contract; see `advanced.shared_strategy`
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

namespace public_view {

using namespace std::string_view_literals;

struct profile {
  unsigned id;
  std::string name;
  std::string token;
};

namespace reflected_scope {

constexpr auto public_fields = //
  []<typename _F>(omni::data_member_meta_t<_F>) {
    return std::bool_constant< //
      std::string_view{omni::data_member_meta_t<_F>{}.name()} != "token">{};
  };

} // namespace reflected_scope

constexpr auto profile_strategy =
  omni::protobuf::message_strategy
    .tdm_record([](auto s) {
      return s.tdm_filter_fields(
        [](auto) { return reflected_scope::public_fields; });
    })
    .tdm_field_numbers([](auto) {
      // make_tuple preserves the outer dictionary; tuple CTAD copies its entry.
      return std::make_tuple(std::tuple{"id"sv, 17u});
    });

constexpr auto strategy_for = []<typename T>(omni::type_t<T>) {
  if constexpr (std::is_same_v<T, profile>)
    return profile_strategy;
  else
    return omni::protobuf::message_strategy;
};

} // namespace public_view

/** `.strategy_for` is a callable member selecting a `message_strategy_t` for
 * each record type, including records reached through nested containers.
 * Its default returns `message_strategy`. That strategy's `.record` is the
 * shared `mapping::record_strategy_t`; `.field_numbers` is protobuf-specific.
 *
 * The same selector configures wire reading, writing, and schema generation.
 * Filtering leaves numbering gaps. Explicit IDs are checked against all
 * original fields, including filtered fields; overrides cannot collide with
 * retained default IDs. Aliases do not change the numeric wire contract.
 *
 * C++11 selectors can inherit `strategy_for_t` and add a typed overload:
 *
 * struct select_profile: omni::protobuf::strategy_for_t {
 *   using omni::protobuf::strategy_for_t::operator();
 *   auto operator()(omni::type_t<public_view::profile>) const
 *     -> decltype(public_view::profile_strategy) {
 *     return public_view::profile_strategy;
 *   }
 * };
 *
 * Name the filter callable before C++14 as well. A complete C++11 example is
 * in `extras/extensions/protobuf/strategy_model.hpp`; its typed string token
 * avoids the C++11 string-view comparison restriction. */
TEST(advanced, shared_strategy) {
  const auto serialize = omni::protobuf::serialize.tdm_strategy_for(
    [](auto) { return public_view::strategy_for; });
  const auto deserialize = omni::protobuf::deserialize.tdm_strategy_for(
    [](auto) { return public_view::strategy_for; });
  const auto render_proto = omni::protobuf::render_proto.tdm_strategy_for(
    [](auto) { return public_view::strategy_for; });
  const public_view::profile source{.id = 7,
    .name = "Ada",
    .token = "not-public"};

  const auto bytes = serialize(source);
  EXPECT_EQ((std::string{"\x88\x01\x07\x12\x03"
                         "Ada",
              8}),
    bytes);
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
 * `.tdm_strategy_for` is the functional-update form across C++11 and later. */
TEST(advanced, designated_configuration) {
  constexpr omni::protobuf::serialize_t serialize{
    .strategy_for = public_view::strategy_for};
  constexpr omni::protobuf::deserialize_t deserialize{
    .strategy_for = public_view::strategy_for};
  constexpr omni::protobuf::render_proto_t render_proto{
    .strategy_for = public_view::strategy_for};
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

/** Unknown fields are skipped; the last singular scalar occurrence wins.
 * Repeated values append. Multiple occurrences of a singular embedded message
 * merge, while a repeated message field appends independent records. Duplicate
 * map keys replace the previous value. Packed/unpacked numeric repetitions are
 * both accepted. */
TEST(advanced, wire_occurrences) {
  // Field 1 = 7, unknown field 2 = 42, then field 1 = 9.
  const auto result = omni::protobuf::deserialize(omni::type<models::counter>,
    std::string{"\x08\x07\x10\x2a\x08\x09", 6});

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(9, result->value);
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

auto nonnegative(int v) -> omni::compat::expected<int, std::string_view> {
  if (v < 0)
    return omni::compat::unexpected{"negative day"sv};
  return v;
}

auto ordered(date_range v)
  -> omni::compat::expected<date_range, std::string_view> {
  if (v.end < v.begin)
    return omni::compat::unexpected{"end precedes begin"sv};
  return v;
}

constexpr auto strategy_for = []<typename T>(omni::type_t<T>) {
  if constexpr (std::is_same_v<T, date_range>) {
    return omni::protobuf::message_strategy.tdm_record([](auto s) {
      return s
        .tdm_validate_fields([](auto) {
          return std::tuple{
            std::tuple{"begin"sv, &nonnegative},
            std::tuple{"end"sv, &nonnegative},
          };
        })
        .tdm_finalize([](auto) { return ordered; });
    });
  } else {
    return omni::protobuf::message_strategy;
  }
};

} // namespace validation

/** The shared strategy's `.validate_fields` associates canonical names with
 * value-preserving checks. Each returns `expected<T, Error>`; string-like
 * errors are copied into the mapping result. Field checks also see omitted
 * defaults, including absent optionals. Nested optionals are traversed only
 * when present. Serialization does not run deserialization validators. */
TEST(advanced, field_validation) {
  const auto deserialize = omni::protobuf::deserialize.tdm_strategy_for(
    [](auto) { return validation::strategy_for; });
  const auto bytes =
    omni::protobuf::serialize(validation::date_range{.begin = -1, .end = 4});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  const auto result = deserialize(omni::type<validation::date_range>, *bytes);
  EXPECT_FALSE(result);
  if (!result)
    EXPECT_EQ("negative day", result.error());
}

/** `.finalize` checks relationships within a completed record after its child
 * and field checks succeed. Decoding and protobuf merging finish first, so an
 * early occurrence cannot fail validation if a later occurrence replaces it.
 * A failed nested record stops the validation pass before parent finalization.
 * These runtime checks are not inferred as `.proto` options. */
TEST(advanced, record_validation) {
  const auto deserialize = omni::protobuf::deserialize.tdm_strategy_for(
    [](auto) { return validation::strategy_for; });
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
