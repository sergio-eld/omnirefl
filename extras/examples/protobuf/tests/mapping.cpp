#include "model.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <gtest/gtest.h>
#include <map>
#include <omnirefl/protobuf.hpp>
#include <string>
#include <vector>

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

// The leading byte prevents aligned reference access to the string.
#if defined(_MSC_VER) && !defined(__clang__)
// FIXME: [high] MSVC 19.43 reports C4315 for the unaligned members these
// tests deliberately exercise. Keep the suppression local until a portable
// fixture can exercise the same layout without triggering the warning.
#  pragma warning(push)
#  pragma warning(disable : 4315)
#endif
#pragma pack(push, 1)
struct packed_text {
  char prefix;
  std::string text;
};
struct packed_nested {
  char prefix;
  wire_models::location value;
};
#pragma pack(pop)
#if defined(_MSC_VER) && !defined(__clang__)
#  pragma warning(pop)
#endif

TEST(protobuf_mapping, reads_and_defaults_packed_text) {
  const auto policy = omni::mapping::record_policy.tdm_defaults_by_name(
    omni::fn::constant(omni::mapping::defaults_dict(
      std::make_pair("text", omni::fn::constant(std::string{"default"})))));
  // This selector supplies one policy for this single-record schema.
  const auto selector = omni::fn::constant(
    omni::protobuf::message_policy.tdm_record(omni::fn::constant(policy)));
  const auto read =
    omni::protobuf::deserialize.tdm_select_policy(omni::fn::constant(selector));

  const auto supplied =
    read(omni::type_t<packed_text>{}, std::string{"\x12\x03" "abc", 5});
  EXPECT_TRUE(supplied) << supplied.error();
  if (supplied)
    EXPECT_EQ("abc", supplied->text);

  const auto omitted = read(omni::type_t<packed_text>{}, std::string{});
  EXPECT_TRUE(omitted) << omitted.error();
  if (omitted)
    EXPECT_EQ("default", omitted->text);
}

TEST(protobuf_mapping, reads_packed_nested_records_without_equality) {
  const auto result = omni::protobuf::deserialize(omni::type_t<packed_nested>{},
    std::string{"\x12\x07\x0a\x03" "abc" "\x10\x07", 9});
  EXPECT_TRUE(result) << result.error();
  if (result) {
    EXPECT_EQ("abc", result->value.city);
    EXPECT_EQ(7, result->value.count);
  }
}

struct bitfield_record {
  unsigned value : 3;
};

struct inferred_enum_record {
  enum status { off = 0, on = 1 };
  status value;
};

struct fixed_enum_record {
  enum status : int { off = 0, on = 1 };
  status value;
};

TEST(protobuf_mapping, rejects_enum_types_with_an_inferred_underlying_type) {
  EXPECT_FALSE(
    omni::protobuf::serialize(inferred_enum_record{inferred_enum_record::off}));
  const auto result = omni::protobuf::deserialize(
    omni::type_t<inferred_enum_record>{},
    std::string{"\x08\x02", 2});
  EXPECT_FALSE(result);
  if (!result)
    EXPECT_NE(std::string::npos,
      result.error().find("fixed enum underlying type"));
  EXPECT_FALSE(
    omni::protobuf::render_proto(omni::type_t<inferred_enum_record>{}));
}

TEST(protobuf_mapping, preserves_unknown_values_of_fixed_enums) {
  const auto positive = omni::protobuf::deserialize(
    omni::type_t<fixed_enum_record>{},
    std::string{"\x08\x02", 2});
  EXPECT_TRUE(positive);
  if (positive)
    EXPECT_EQ(2, static_cast<int>(positive->value));

  const auto negative = omni::protobuf::deserialize(
    omni::type_t<fixed_enum_record>{},
    std::string{"\x08\xff\xff\xff\xff\xff\xff\xff\xff\xff\x01", 11});
  EXPECT_TRUE(negative);
  if (negative)
    EXPECT_EQ(-1, static_cast<int>(negative->value));
}

struct digest {
  std::array<std::uint8_t, 2> bytes;
};

TEST(protobuf_mapping, reads_exact_size_bytes_without_varint_conversion) {
  const std::vector<std::uint8_t> input{0x0a, 2, 0, 0xff};
  const auto result =
    omni::protobuf::deserialize(omni::type_t<digest>{}, input);
  ASSERT_TRUE(result) << result.error();
  EXPECT_EQ((std::array<std::uint8_t, 2>{{0, 0xff}}), result->bytes);

  // A complete wire value can still be too short for the destination.
  EXPECT_FALSE(omni::protobuf::deserialize(omni::type_t<digest>{},
    std::vector<std::uint8_t>{0x0a, 1, 0}));
}

struct boolean_sequence {
  std::vector<bool> values;
};

TEST(protobuf_mapping, round_trips_boolean_sequences) {
  const boolean_sequence source{{true, false, true}};
  const auto bytes = omni::protobuf::serialize(source);
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  const auto result =
    omni::protobuf::deserialize(omni::type_t<boolean_sequence>{}, *bytes);
  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(source.values, result->values);
}

struct unsupported_readonly_field {
  const int *const value = nullptr;
};

TEST(protobuf_mapping, rejects_unsupported_readonly_fields_in_every_direction) {
  EXPECT_FALSE(omni::protobuf::serialize(unsupported_readonly_field{}));
  EXPECT_FALSE(omni::protobuf::deserialize(
    omni::type_t<unsupported_readonly_field>{},
    std::string{}));
  EXPECT_FALSE(
    omni::protobuf::render_proto(omni::type_t<unsupported_readonly_field>{}));
}

TEST(protobuf_mapping, rejects_values_outside_the_bitfield_width) {
  const auto valid = omni::protobuf::deserialize(
    omni::type_t<bitfield_record>{},
    std::string{"\x08\x07", 2});
  EXPECT_TRUE(valid);
  if (valid)
    EXPECT_EQ(7u, valid->value);

  const auto invalid = omni::protobuf::deserialize(
    omni::type_t<bitfield_record>{},
    std::string{"\x08\x08", 2});
  EXPECT_FALSE(invalid);
  if (!invalid)
    EXPECT_NE(std::string::npos,
      invalid.error().find("bitfield_record.value: value 8 is truncated to 0"));
}

TEST(protobuf_mapping, matches_the_published_varint_example) {
  const auto bytes = omni::protobuf::serialize(integer_record{150});
  EXPECT_TRUE(bytes);
  if (!bytes)
    return;
  EXPECT_EQ((std::vector<std::uint8_t>{8, 0x96, 1}), *bytes);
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

struct floating_sequences {
  std::vector<float> floats;
  std::vector<double> doubles;
};

TEST(protobuf_mapping, exchanges_packed_and_unpacked_floating_point_values) {
  const floating_sequences source{{1.0F, -2.0F}, {1.0, -2.0}};
  const std::string expected{
    "\x0a\x08\x00\x00\x80\x3f\x00\x00\x00\xc0"
    "\x12\x10\x00\x00\x00\x00\x00\x00\xf0\x3f"
    "\x00\x00\x00\x00\x00\x00\x00\xc0", 28};
  const auto bytes = omni::protobuf::serialize(source);

  ASSERT_TRUE(bytes) << bytes.error();
  ASSERT_EQ(expected.size(), bytes->size());
  EXPECT_EQ(0, std::memcmp(expected.data(), bytes->data(), expected.size()));

  // Another packed float block, an unpacked double, and an empty block append
  // to the preceding repetitions without overwriting them.
  const auto result = omni::protobuf::deserialize(
    omni::type_t<floating_sequences>{},
    expected
      + std::string{
        "\x0a\x04\x00\x00\x40\x40" "\x11\x00\x00\x00\x00\x00\x00\x08\x40\x0a\x00",
        17});

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ((std::vector<float>{1.0F, -2.0F, 3.0F}), result->floats);
    EXPECT_EQ((std::vector<double>{1.0, -2.0, 3.0}), result->doubles);
  }
}

class incomplete_packed_float: public testing::TestWithParam<std::string> {};

TEST_P(incomplete_packed_float, rejects_an_incomplete_element) {
  const auto result =
    omni::protobuf::deserialize(omni::type_t<floating_sequences>{}, GetParam());

  EXPECT_FALSE(result);
}

INSTANTIATE_TEST_SUITE_P(protobuf_mapping,
  incomplete_packed_float,
  testing::Values(std::string{"\x0a\x03\x00\x00\x80", 5},
    std::string{"\x12\x07\x00\x00\x00\x00\x00\x00\xf0", 9}));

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

// Independent wire framing keeps deep-input coverage on C++11 without Google.
std::string length_delimited(char tag, const std::string &payload) {
  std::string result(1, tag);
  auto length = payload.size();
  while (length >= 0x80) {
    result.push_back(static_cast<char>((length & 0x7f) | 0x80));
    length >>= 7;
  }
  result.push_back(static_cast<char>(length));
  result += payload;
  return result;
}

TEST(protobuf_mapping, accepts_scalar_payloads_at_the_message_depth_limit) {
  // 32 map entries and their values consume 64 nested-message levels.
  // The leaf's unknown string is skipped, without consuming another level.
  std::string input{"\x12\x01x", 3};
  std::string canonical;
  for (unsigned level = 0; level != 32; ++level) {
    input = length_delimited('\x0a',
      std::string{"\x0a\x01n", 3} + length_delimited('\x12', input));
    canonical = length_delimited('\x0a',
      std::string{"\x0a\x01n", 3} + length_delimited('\x12', canonical));
  }
  const auto result =
    omni::protobuf::deserialize(omni::type_t<recursive_message>{}, input);
  ASSERT_TRUE(result) << result.error();
  const auto encoded = omni::protobuf::serialize(*result);

  ASSERT_TRUE(encoded) << encoded.error();
  ASSERT_EQ(canonical.size(), encoded->size());
  EXPECT_EQ(0,
    std::memcmp(canonical.data(), encoded->data(), canonical.size()));
}

TEST(protobuf_mapping, bounds_nested_map_messages_consistently) {
  recursive_message shallow{};
  auto *node = &shallow;
  // Each map entry adds wire nesting; 30 record levels approach the limit.
  for (unsigned depth = 0; depth != 30; ++depth)
    node = &node->children["next"];
  const auto encoded = omni::protobuf::serialize(shallow);
  EXPECT_TRUE(encoded) << encoded.error();
  if (!encoded)
    return;
  EXPECT_TRUE(
    omni::protobuf::deserialize(omni::type_t<recursive_message>{}, *encoded));
  recursive_message deep{};
  node = &deep;
  for (unsigned depth = 0; depth != 80; ++depth)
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
      omni::compat::span<const std::uint8_t>{encoded->data(), cut}));
  }
}

TEST(protobuf_mapping, rejects_excessive_nesting_while_decoding) {
  // Compose a message deeper than the writer permits, using wire framing only.
  std::string message;
  for (unsigned depth = 0; depth != 80; ++depth)
    message = length_delimited('\x0a',
      std::string{"\x0a\x01n", 3} + length_delimited('\x12', message));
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

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
