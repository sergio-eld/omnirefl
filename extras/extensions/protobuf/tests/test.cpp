#include <omnirefl/protobuf.hpp>
#include "../model.hpp"
#include <gtest/gtest.h>

namespace {

void expect_sample(const wire_models::packet &value) {
  const auto expected = wire_models::sample();
  EXPECT_EQ(expected.id, value.id);
  EXPECT_EQ(expected.total, value.total);
  EXPECT_EQ(expected.active, value.active);
  EXPECT_FLOAT_EQ(expected.ratio, value.ratio);
  EXPECT_DOUBLE_EQ(expected.measurement, value.measurement);
  EXPECT_EQ(expected.title, value.title);
  EXPECT_EQ(expected.state, value.state);
  EXPECT_EQ(expected.nested.city, value.nested.city);
  EXPECT_EQ(expected.nested.count, value.nested.count);
  EXPECT_EQ(expected.samples, value.samples);
  EXPECT_EQ(expected.labels, value.labels);
  EXPECT_EQ(expected.scores, value.scores);
}

TEST(protobuf_mapping, round_trips_records_repeated_values_and_maps) {
  const auto bytes = omni::protobuf::serialize(wire_models::sample());
  ASSERT_TRUE(bytes) << bytes.error();
  const auto result = omni::protobuf::deserialize<wire_models::packet>(*bytes);
  ASSERT_TRUE(result) << result.error();
  expect_sample(*result);
}

struct integer_record { int value; };
TEST(protobuf_mapping, matches_the_published_varint_example) {
  const auto bytes = omni::protobuf::serialize(integer_record{150});
  ASSERT_TRUE(bytes);
  EXPECT_EQ(std::string("\x08\x96\x01", 3), *bytes);
}

TEST(protobuf_mapping, accepts_packed_and_unpacked_numeric_repetitions) {
  // packet.samples is field 9: packed [1, 2], followed by unpacked 3.
  const auto value = omni::protobuf::deserialize<wire_models::packet>(
    std::string("\x4a\x02\x01\x02\x48\x03", 6));
  ASSERT_TRUE(value) << value.error();
  EXPECT_EQ((std::vector<int>{1, 2, 3}), value->samples);
}

TEST(protobuf_mapping, skips_unknown_fields_and_retains_the_last_singular_value) {
  const auto value = omni::protobuf::deserialize<integer_record>(
    std::string("\x08\x01\x12\x03xyz\x08\x02", 9));
  ASSERT_TRUE(value) << value.error();
  EXPECT_EQ(2, value->value);
}

TEST(protobuf_mapping, merges_repeated_occurrences_of_a_nested_message) {
  // packet.nested is field 8: city in the first occurrence, count in the next.
  const auto value = omni::protobuf::deserialize<wire_models::packet>(
    std::string("\x42\x03\x0a\x01x\x42\x02\x10\x07", 9));
  ASSERT_TRUE(value) << value.error();
  EXPECT_EQ("x", value->nested.city);
  EXPECT_EQ(7, value->nested.count);
}

class malformed_protobuf: public testing::TestWithParam<std::string> {};
TEST_P(malformed_protobuf, rejects_malformed_input_without_returning_a_record) {
  EXPECT_FALSE(omni::protobuf::deserialize<wire_models::packet>(GetParam()));
}
INSTANTIATE_TEST_SUITE_P(wire, malformed_protobuf, testing::Values(
  std::string("\x00", 1), // Field zero.
  std::string("\x80", 1), // Truncated key.
  std::string("\x08\x80", 2), // Truncated scalar.
  std::string("\x32\xff\xff\x7f", 4), // Length exceeds remaining input.
  std::string("\x0b", 1), // Deprecated group.
  std::string("\x25\x01", 2), // Truncated float.
  std::string("\x08\xff\xff\xff\xff\xff\xff\xff\xff\xff\x02", 11)));

TEST(protobuf_mapping, renders_the_same_numbering_as_the_wire_format) {
  const auto schema = omni::protobuf::render_proto<wire_models::packet>();
  EXPECT_NE(std::string::npos, schema.find("syntax = \"proto3\";"));
  EXPECT_NE(std::string::npos, schema.find("int32 id = 1;"));
  EXPECT_NE(std::string::npos, schema.find("repeated int32 samples = 9;"));
  EXPECT_NE(std::string::npos, schema.find("map<string, int32> scores = 11;"));
}

} // namespace

#if defined(OMNI_PROTOBUF_ORACLE)
#include "google_oracle.hpp"
namespace {
TEST(protobuf_interoperability, google_reads_omnirefl_output) {
  const auto bytes = omni::protobuf::serialize(wire_models::sample());
  ASSERT_TRUE(bytes) << bytes.error();
  EXPECT_TRUE(google_accepts_sample(*bytes));
}

TEST(protobuf_interoperability, omnirefl_reads_google_output) {
  const auto result = omni::protobuf::deserialize<wire_models::packet>(
    google_encode_sample());
  ASSERT_TRUE(result) << result.error();
  expect_sample(*result);
}
} // namespace
#endif
