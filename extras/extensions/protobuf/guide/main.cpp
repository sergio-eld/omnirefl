/** Executable Protobuf mapping guide.
 * Examples use C++20 syntax for brevity; the public interface supports C++11.
 * Search for TEST(suite, topic), or select it with --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.round_trip_record - wire bytes and an explicitly requested record
 *   basics.mapping_result - successful values and owned error messages
 *   basics.repeated_and_unknown_fields - Protobuf occurrence rules
 *   basics.render_schema - inspect declaration-order wire numbering
 * Advanced
 *   advanced.explicit_core_mapping - compose the core operations directly
 */

#include <omnirefl/protobuf.hpp>

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about GTest conditionals inside unbraced assertion guards.
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-else"
#endif

namespace {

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

struct counter { int value; };

} // namespace models

/** serialize returns owned bytes; deserialize requests a destination type.
 * Field numbers follow accessible non-static member declaration order. Nested
 * records, vectors, and maps are mapped recursively. */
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

  // Before C++14: omni::type_t<models::packet>{}.
  const auto result = omni::protobuf::deserialize(
    omni::type<models::packet>, *bytes);

  EXPECT_EQ(source, result);
}

/** expected contains either a complete record or an owned diagnostic string.
 * An empty message is valid: absent members retain value-initialized defaults.
 * Invalid input returns an error instead of a partially populated record. */
TEST(basics, mapping_result) {
  const auto empty = omni::protobuf::deserialize(
    omni::type<models::packet>, std::string{});
  const auto invalid = omni::protobuf::deserialize(
    omni::type<models::packet>, std::string{"\x08\x80", 2});

  EXPECT_EQ(models::packet{}, empty);
  EXPECT_FALSE(invalid);
  if (!invalid)
    EXPECT_EQ("truncated varint", invalid.error());
}

/** Wire occurrences are matched against the reflected record schema. Unknown
 * fields are skipped; later singular values win. Repeated values append and
 * repeated nested messages merge according to Protobuf semantics. */
TEST(basics, repeated_and_unknown_fields) {
  // Field 1 = 7, unknown field 2 = 42, then field 1 = 9.
  const auto result = omni::protobuf::deserialize(
    omni::type<models::counter>, std::string{"\x08\x07\x10\x2a\x08\x09", 6});

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(9, result->value);
}

/** render_proto produces a proto3 schema matching the wire mapping. Changing
 * member declaration order changes field numbers; this proof of concept does
 * not yet provide stable explicit IDs for evolving published schemas. */
TEST(basics, render_schema) {
  const auto schema = omni::protobuf::render_proto(omni::type<models::packet>);

  EXPECT_NE(std::string::npos, schema.find("int32 id = 1;"));
  EXPECT_NE(std::string::npos, schema.find("string title = 2;"));
  EXPECT_NE(std::string::npos, schema.find("repeated int32 samples = 4;"));
  EXPECT_NE(std::string::npos, schema.find("map<string, int32> scores = 5;"));
}

/** Public entry points expose core functions directly: no configuration is
 * hidden or bound. Input views are borrowed only for the call; resulting
 * records, serialized bytes, and diagnostic strings own their storage. */
TEST(advanced, explicit_core_mapping) {
  const auto bytes = omni::protobuf::core::serialize(models::counter{150});
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  const auto result = omni::protobuf::core::deserialize(
    omni::type<models::counter>, *bytes);

  EXPECT_EQ((std::string{"\x08\x96\x01", 3}), *bytes);
  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(150, result->value);
}

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
