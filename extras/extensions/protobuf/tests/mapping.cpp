#include "../model.hpp"
#include <cstdint>
#include <gtest/gtest.h>
#include <map>
#include <omnirefl/protobuf.hpp>
#include <string>
#include <vector>
#if defined(OMNI_PROTOBUF_ORACLE)
#  include "google_oracle.hpp"
#endif

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about GTest conditionals inside unbraced assertion guards.
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-else"
#endif

namespace {

TEST(protobuf_mapping, round_trips_records_repeated_values_and_maps) {
  const auto bytes = omni::protobuf::serialize(wire_models::sample());
  EXPECT_TRUE(bytes) << bytes.error();
  if (!bytes)
    return;
  const auto result =
    omni::protobuf::deserialize(omni::type_t<wire_models::packet>{}, *bytes);
  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;
  const auto expected = wire_models::sample();
  EXPECT_EQ(expected.id, result->id);
  EXPECT_EQ(expected.total, result->total);
  EXPECT_EQ(expected.active, result->active);
  EXPECT_FLOAT_EQ(expected.ratio, result->ratio);
  EXPECT_DOUBLE_EQ(expected.measurement, result->measurement);
  EXPECT_EQ(expected.title, result->title);
  EXPECT_EQ(expected.state, result->state);
  EXPECT_EQ(expected.nested.city, result->nested.city);
  EXPECT_EQ(expected.nested.count, result->nested.count);
  EXPECT_EQ(expected.samples, result->samples);
  EXPECT_EQ(expected.labels, result->labels);
  EXPECT_EQ(expected.scores, result->scores);
  EXPECT_EQ(expected.level, result->level);
}

struct integer_record {
  int value;
};
struct text_record {
  std::string value;
};
TEST(protobuf_mapping, matches_the_published_varint_example) {
  const auto bytes = omni::protobuf::serialize(integer_record{150});
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  EXPECT_EQ(std::string("\x08\x96\x01", 3), *bytes);
}

TEST(protobuf_mapping, reads_a_bounded_input_view) {
  const std::string framed{"x\x08\x96\x01y", 5};
  const omni::compat::string_view input{framed.data() + 1, 3};
  const auto result =
    omni::protobuf::deserialize(omni::type_t<integer_record>{}, input);

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(150, result->value);
}

TEST(protobuf_mapping, retains_diagnostics_after_input_storage_expires) {
  const auto result = [](std::string bytes) {
    return omni::protobuf::deserialize(omni::type_t<integer_record>{},
      omni::compat::string_view{bytes.data(), bytes.size()});
  }(std::string{"\x08\x80", 2});

  EXPECT_FALSE(result);
  if (!result)
    EXPECT_EQ("truncated varint", result.error());
}

TEST(protobuf_mapping, accepts_packed_and_unpacked_numeric_repetitions) {
  // packet.samples is field 9: packed [1, 2], followed by unpacked 3.
  const auto value =
    omni::protobuf::deserialize(omni::type_t<wire_models::packet>{},
      std::string("\x4a\x02\x01\x02\x48\x03", 6));
  EXPECT_TRUE(value) << value.error();
  if (!value)
    return;
  EXPECT_EQ((std::vector<int>{1, 2, 3}), value->samples);
}

TEST(protobuf_mapping,
  skips_unknown_fields_and_retains_the_last_singular_value) {
  const auto value = omni::protobuf::deserialize(omni::type_t<integer_record>{},
    std::string("\x08\x01\x12\x03xyz\x08\x02", 9));
  EXPECT_TRUE(value) << value.error();
  if (!value)
    return;
  EXPECT_EQ(2, value->value);
}

TEST(protobuf_mapping, merges_repeated_occurrences_of_a_nested_message) {
  // packet.nested is field 8: city in the first occurrence, count in the next.
  const auto value =
    omni::protobuf::deserialize(omni::type_t<wire_models::packet>{},
      std::string("\x42\x03\x0a\x01x\x42\x02\x10\x07", 9));
  EXPECT_TRUE(value) << value.error();
  if (!value)
    return;
  EXPECT_EQ("x", value->nested.city);
  EXPECT_EQ(7, value->nested.count);
}

struct optional_message {
  omni::compat::optional<wire_models::location> value;
};

TEST(protobuf_mapping, merges_present_optional_messages) {
  const auto result =
    omni::protobuf::deserialize(omni::type_t<optional_message>{},
      std::string("\x0a\x03\x0a\x01x\x0a\x02\x10\x07", 9));
  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;
  EXPECT_TRUE(result->value);
  if (!result->value)
    return;
  EXPECT_EQ("x", result->value->city);
  EXPECT_EQ(7, result->value->count);
}

struct recursive_message {
  std::map<std::string, recursive_message> children;
};

TEST(protobuf_mapping, bounds_nested_map_messages_consistently) {
  recursive_message shallow{};
  auto *node = &shallow;
  for (unsigned depth = 0;
    depth < omni::protobuf::detail::nesting_limit / 2 - 2;
    ++depth)
    node = &node->children["next"];
  const auto encoded = omni::protobuf::serialize(shallow);
  EXPECT_TRUE(encoded) << encoded.error();
  if (!encoded)
    return;
  EXPECT_TRUE(
    omni::protobuf::deserialize(omni::type_t<recursive_message>{}, *encoded));
  recursive_message deep{};
  node = &deep;
  for (unsigned depth = 0; depth <= omni::protobuf::detail::nesting_limit;
    ++depth)
    node = &node->children["next"];
  EXPECT_FALSE(omni::protobuf::serialize(deep));
}

TEST(protobuf_mapping, rejects_every_truncated_length_delimited_value) {
  const auto encoded =
    omni::protobuf::serialize(text_record{"a longer payload"});
  EXPECT_TRUE(encoded) << encoded.error();
  if (!encoded)
    return;
  // An empty message is valid; every nonempty incomplete prefix of this one
  // string field is truncated, either in its length or in its payload.
  for (std::size_t cut = 1; cut < encoded->size(); ++cut) {
    SCOPED_TRACE(cut);
    EXPECT_FALSE(omni::protobuf::deserialize(omni::type_t<text_record>{},
      encoded->substr(0, cut)));
  }
}

TEST(protobuf_mapping, rejects_excessive_nesting_while_decoding) {
  // Compose a message deeper than the writer permits, using wire framing only.
  std::string message;
  for (unsigned depth = 0; depth <= omni::protobuf::detail::nesting_limit;
    ++depth) {
    std::string entry("\x0a\x01n\x12", 4);
    omni::protobuf::detail::varint(&entry, message.size());
    entry += message;
    message = "\x0a";
    omni::protobuf::detail::varint(&message, entry.size());
    message += entry;
  }
  const auto result =
    omni::protobuf::deserialize(omni::type_t<recursive_message>{}, message);
  EXPECT_FALSE(result);
  if (!result)
    EXPECT_NE(std::string::npos, result.error().find("nesting"));
}

class malformed_protobuf: public testing::TestWithParam<std::string> {};
TEST_P(malformed_protobuf, rejects_malformed_input_without_returning_a_record) {
  EXPECT_FALSE(omni::protobuf::deserialize(omni::type_t<wire_models::packet>{},
    GetParam()));
}
INSTANTIATE_TEST_SUITE_P(wire,
  malformed_protobuf,
  testing::Values(std::string("\x00", 1), // Field zero.
    std::string("\x80", 1), // Truncated key.
    std::string("\x08\x80", 2), // Truncated scalar.
    std::string("\x32\xff\xff\x7f", 4), // Length exceeds remaining input.
    std::string("\x0b", 1), // Deprecated group.
    std::string("\x25\x01", 2), // Truncated float.
    std::string("\x08\xff\xff\xff\xff\xff\xff\xff\xff\xff\x02", 11)));

TEST(protobuf_mapping, renders_the_same_numbering_as_the_wire_format) {
  const auto schema =
    omni::protobuf::render_proto(omni::type_t<wire_models::packet>{});
  EXPECT_TRUE(schema);
  if (!schema)
    return;
  EXPECT_NE(std::string::npos, schema->find("syntax = \"proto3\";"));
  EXPECT_NE(std::string::npos, schema->find("int32 id = 1;"));
  EXPECT_NE(std::string::npos, schema->find("repeated int32 samples = 9;"));
  EXPECT_NE(std::string::npos, schema->find("map<string, int32> scores = 11;"));
}

#if defined(OMNI_PROTOBUF_ORACLE)
TEST(protobuf_interoperability, google_reads_omnirefl_output) {
  const auto bytes = omni::protobuf::serialize(wire_models::sample());
  EXPECT_TRUE(bytes) << bytes.error();
  if (!bytes)
    return;
  const auto result = google_decode(*bytes);
  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;
  const auto expected = wire_models::sample();
  EXPECT_EQ(expected.id, result->id);
  EXPECT_EQ(expected.total, result->total);
  EXPECT_EQ(expected.active, result->active);
  EXPECT_FLOAT_EQ(expected.ratio, result->ratio);
  EXPECT_DOUBLE_EQ(expected.measurement, result->measurement);
  EXPECT_EQ(expected.title, result->title);
  EXPECT_EQ(expected.state, result->state);
  EXPECT_EQ(expected.nested.city, result->nested.city);
  EXPECT_EQ(expected.nested.count, result->nested.count);
  EXPECT_EQ(expected.samples, result->samples);
  EXPECT_EQ(expected.labels, result->labels);
  EXPECT_EQ(expected.scores, result->scores);
  EXPECT_EQ(expected.level, result->level);
}

TEST(protobuf_interoperability, omnirefl_reads_google_output) {
  const auto result =
    omni::protobuf::deserialize(omni::type_t<wire_models::packet>{},
      google_encode_sample());
  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;
  const auto expected = wire_models::sample();
  EXPECT_EQ(expected.id, result->id);
  EXPECT_EQ(expected.total, result->total);
  EXPECT_EQ(expected.active, result->active);
  EXPECT_FLOAT_EQ(expected.ratio, result->ratio);
  EXPECT_DOUBLE_EQ(expected.measurement, result->measurement);
  EXPECT_EQ(expected.title, result->title);
  EXPECT_EQ(expected.state, result->state);
  EXPECT_EQ(expected.nested.city, result->nested.city);
  EXPECT_EQ(expected.nested.count, result->nested.count);
  EXPECT_EQ(expected.samples, result->samples);
  EXPECT_EQ(expected.labels, result->labels);
  EXPECT_EQ(expected.scores, result->scores);
  EXPECT_EQ(expected.level, result->level);
}
#endif

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
