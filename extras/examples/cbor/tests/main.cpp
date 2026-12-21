#include <omnirefl/cbor.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <vector>

#if defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
#  include <span>
#endif

#if defined(OMNI_CBOR_ORACLE)
#  include "libcbor_oracle.hpp"
#endif

namespace {

enum class phase { waiting = 0, complete = 3 };

struct position {
  int row;
  int column;
};

struct document {
  int id;
  std::string label;
  bool active;
  double reading;
  phase state;
  position origin;
  std::vector<int> samples;
  std::map<std::string, int> counts;
};

document make_sample_doc() {
  return {-7,
    "CBOR sample",
    true,
    1.5,
    phase::complete,
    {4, -2},
    {1, -2, 300},
    {{"x", 2}, {"y", -3}}};
}

TEST(cbor_mapping, round_trips_nested_records_arrays_maps_and_enums) {
  const auto bytes = omni::cbor::serialize(make_sample_doc());

  EXPECT_TRUE(bytes) << bytes.error();
  if (!bytes)
    return;

  const auto result = omni::cbor::deserialize(omni::type_t<document>{}, *bytes);

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;

  const auto expected = make_sample_doc();

  EXPECT_EQ(expected.id, result->id);
  EXPECT_EQ(expected.label, result->label);
  EXPECT_EQ(expected.active, result->active);
  EXPECT_DOUBLE_EQ(expected.reading, result->reading);
  EXPECT_EQ(expected.state, result->state);
  EXPECT_EQ(expected.origin.row, result->origin.row);
  EXPECT_EQ(expected.origin.column, result->origin.column);
  EXPECT_EQ(expected.samples, result->samples);
  EXPECT_EQ(expected.counts, result->counts);
}

struct integer_record {
  int value;
};

struct real_record {
  double value;
};

struct unsigned_record {
  std::uint64_t value;
};

struct optional_record {
  omni::compat::optional<int> value;
};

struct binary_record {
  std::vector<std::uint8_t> value;
};

struct fixed_binary_record {
  std::array<std::uint8_t, 2> value;
};

struct text_record {
  std::string value;
};

struct boolean_record {
  bool value;
};

TEST(cbor_mapping, uses_standard_map_text_and_integer_encodings) {
  const auto bytes = omni::cbor::serialize(integer_record{1000});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  // {"value": 1000}, RFC 8949 major types 5, 3, 0.
  const std::vector<std::uint8_t>
    expected{0xa1, 0x65, 'v', 'a', 'l', 'u', 'e', 0x19, 3, 0xe8};
  EXPECT_EQ(expected, *bytes);
}

TEST(cbor_mapping, reads_only_the_requested_input_view) {
  const omni::compat::string_view framed{"prefix\xa1\x65value\x18\x2asuffix",
    21};
  const auto result = omni::cbor::deserialize(omni::type_t<integer_record>{},
    framed.substr(6, 9));

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(42, result->value);
}

TEST(cbor_mapping, reads_embedded_zero_in_string_input) {
  const std::string input{"\xa1\x65value\x00", 8};
  const auto result =
    omni::cbor::deserialize(omni::type_t<integer_record>{}, input);

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(0, result->value);
}

TEST(cbor_mapping, accepts_half_single_and_double_precision_input) {
  for (const auto &number :
    {std::vector<std::uint8_t>{0xf9, 0x3e, 0},
      std::vector<std::uint8_t>{0xfa, 0x3f, 0xc0, 0, 0},
      std::vector<std::uint8_t>{0xfb, 0x3f, 0xf8, 0, 0, 0, 0, 0, 0}}) {
    std::vector<std::uint8_t> encoded{0xa1, 0x65, 'v', 'a', 'l', 'u', 'e'};
    encoded.insert(encoded.end(), number.begin(), number.end());
    const auto result =
      omni::cbor::deserialize(omni::type_t<real_record>{}, encoded);

    EXPECT_TRUE(result) << result.error();
    if (!result)
      return;

    EXPECT_DOUBLE_EQ(1.5, result->value);
  }
}

TEST(cbor_mapping, preserves_full_unsigned_range) {
  const auto bytes = omni::cbor::serialize(unsigned_record{UINT64_MAX});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  const auto result =
    omni::cbor::deserialize(omni::type_t<unsigned_record>{}, *bytes);

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(UINT64_MAX, result->value);
}

TEST(cbor_mapping, distinguishes_binary_data_from_utf8_text) {
  const auto bytes = omni::cbor::serialize(binary_record{{0, 0xff}});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  const auto result =
    omni::cbor::deserialize(omni::type_t<binary_record>{}, *bytes);

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ((std::vector<std::uint8_t>{0, 0xff}), result->value);
  EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<text_record>{}, *bytes));
  EXPECT_FALSE(omni::cbor::serialize(text_record{std::string("\xc0\x80", 2)}));
}

TEST(cbor_mapping, requires_exact_length_for_fixed_byte_arrays) {
  const std::array<std::uint8_t, 10> encoded{
    {0xa1, 0x65, 'v', 'a', 'l', 'u', 'e', 0x42, 0, 0xff}};
  const auto result =
    omni::cbor::deserialize(omni::type_t<fixed_binary_record>{}, encoded);

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ((std::array<std::uint8_t, 2>{{0, 0xff}}), result->value);

  EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<fixed_binary_record>{},
    std::vector<std::uint8_t>{0xa1, 0x65, 'v', 'a', 'l', 'u', 'e', 0x41, 0}));
}

#if defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
struct borrowed_binary_record {
  std::span<const std::byte> value;
};

struct owned_binary_record {
  std::vector<std::byte> value;
};

TEST(cbor_mapping, maps_borrowed_bytes_to_an_owned_byte_string) {
  const std::byte payload[]{std::byte{0}, std::byte{255}};
  const auto encoded = omni::cbor::serialize(borrowed_binary_record{payload});

  EXPECT_TRUE(encoded);
  if (!encoded)
    return;

  const auto result = omni::cbor::deserialize(omni::type<owned_binary_record>,
    std::as_bytes(std::span{*encoded}));

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ((std::vector<std::byte>{std::byte{0}, std::byte{255}}),
      result->value);
}
#endif

TEST(cbor_mapping, maps_null_and_present_optional_values) {
  const auto empty =
    omni::cbor::serialize(optional_record{omni::compat::nullopt});
  const auto present = omni::cbor::serialize(optional_record{7});

  EXPECT_TRUE(empty);
  if (!empty)
    return;

  EXPECT_TRUE(present);
  if (!present)
    return;

  const auto a =
    omni::cbor::deserialize(omni::type_t<optional_record>{}, *empty);
  const auto b =
    omni::cbor::deserialize(omni::type_t<optional_record>{}, *present);

  EXPECT_TRUE(a);
  if (!a)
    return;

  EXPECT_TRUE(b);
  if (!b)
    return;

  EXPECT_FALSE(a->value);
  EXPECT_TRUE(b->value);
  if (!b->value)
    return;

  EXPECT_EQ(7, *b->value);
}

TEST(cbor_mapping, skips_unknown_nested_values_and_keeps_the_last_duplicate) {
  const auto result = omni::cbor::deserialize(omni::type_t<integer_record>{},
    omni::compat::string_view("\xa3\x65value\x01\x61x\x82\xa0\xf6\x65value\x02",
      20),
    omni::cbor::unknown_policy::allow);

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;

  EXPECT_EQ(2, result->value);
}

TEST(cbor_mapping, does_not_confuse_half_float_bits_with_a_boolean) {
  EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<boolean_record>{},
    omni::compat::string_view("\xa1\x65value\xf9\x00\x14", 10)));
}

TEST(cbor_mapping, rejects_every_truncated_prefix_of_a_record) {
  const auto encoded = omni::cbor::serialize(make_sample_doc());

  EXPECT_TRUE(encoded) << encoded.error();
  if (!encoded)
    return;

  for (std::size_t cut = 0; cut < encoded->size(); ++cut) {
    SCOPED_TRACE(cut);
    EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<document>{},
      omni::compat::span<const std::uint8_t>{encoded->data(), cut}));
  }
}

enum flag { off, on };

struct flag_record {
  flag value;
};

TEST(cbor_mapping, rejects_out_of_range_unfixed_enums) {
  const auto result =
    omni::cbor::deserialize(omni::type_t<flag_record>{}, "\xa1\x65value\x09");

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_NE(std::string::npos, result.error().find("fixed underlying type"));
    EXPECT_NE(std::string::npos, result.error().find("9"));
  }
}

TEST(cbor_mapping, skips_unknown_scalars_at_the_nesting_limit) {
  std::vector<std::uint8_t> encoded{0xa2, 0x61, 'x'};
  encoded.insert(encoded.end(), omni::cbor::detail::nesting_limit - 1, 0x81);
  encoded.insert(encoded.end(), {0xf6, 0x65, 'v', 'a', 'l', 'u', 'e', 2});

  const auto result = omni::cbor::deserialize(omni::type_t<integer_record>{},
    encoded,
    omni::cbor::unknown_policy::allow);

  EXPECT_TRUE(result) << result.error();
  if (result)
    EXPECT_EQ(2, result->value);
}

TEST(cbor_mapping, bounds_unknown_field_nesting) {
  std::vector<std::uint8_t> encoded{0xa1, 0x61, 'x'};
  encoded.insert(encoded.end(), omni::cbor::detail::nesting_limit + 1, 0x81);
  encoded.push_back(0);

  const auto result = omni::cbor::deserialize(omni::type_t<integer_record>{},
    encoded,
    omni::cbor::unknown_policy::allow);

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_NE(std::string::npos, result.error().find("nesting"));
  }
}

TEST(cbor_mapping, preserves_utf8_and_signed_integer_boundaries) {
  const std::string unicode = "snow \xe2\x98\x83 and \xf0\x9f\x8c\x8d";
  const auto encoded_text = omni::cbor::serialize(text_record{unicode});

  EXPECT_TRUE(encoded_text);
  if (!encoded_text)
    return;

  const auto text =
    omni::cbor::deserialize(omni::type_t<text_record>{}, *encoded_text);

  EXPECT_TRUE(text);
  if (!text)
    return;

  EXPECT_EQ(unicode, text->value);

  for (const auto value :
    {(std::numeric_limits<int>::min)(), (std::numeric_limits<int>::max)()}) {
    const auto encoded = omni::cbor::serialize(integer_record{value});
    EXPECT_TRUE(encoded);
    if (!encoded)
      return;
    const auto decoded =
      omni::cbor::deserialize(omni::type_t<integer_record>{}, *encoded);
    EXPECT_TRUE(decoded);
    if (!decoded)
      return;

    EXPECT_EQ(value, decoded->value);
  }
}

// Each view in this table refers to a static wire literal.
class malformed_cbor:
    public testing::TestWithParam<omni::compat::string_view> {};

TEST_P(malformed_cbor, rejects_invalid_documents_without_returning_a_record) {
  EXPECT_FALSE(
    omni::cbor::deserialize(omni::type_t<integer_record>{}, GetParam()));
}

INSTANTIATE_TEST_SUITE_P(wire,
  malformed_cbor,
  testing::Values(omni::compat::string_view{},
    omni::compat::string_view("\xa1", 1),
    omni::compat::string_view("\xa1\x65value\x19\x01", 9), // Truncated integer.
    omni::compat::string_view(
      "\xa1\x65value\x1b\xff\xff\xff\xff\xff\xff\xff\xff",
      16), // Overflow.
    omni::compat::string_view("\xa1\x65value\x61x", 9), // Incorrect field kind.
    omni::compat::string_view("\xa0\x00", 2), // Trailing data.
    omni::compat::string_view("\xbf\xff",
      2), // Indefinite map: outside the PoC subset.
    omni::compat::string_view("\xa1\x61x\x63\xed\xa0\x80",
      7), // UTF-8 surrogate.
    omni::compat::string_view("\xa1\x61x\xf8\x14",
      5), // Invalid simple-value encoding.
    omni::compat::string_view("\xa1\x61x\x5b\xff\xff\xff\xff\xff\xff\xff\xff",
      12)));

#if defined(OMNI_CBOR_ORACLE)
TEST(cbor_interoperability, libcbor_reads_omnirefl_output) {
  const auto bytes = omni::cbor::serialize(make_sample_doc());

  EXPECT_TRUE(bytes) << bytes.error();
  if (!bytes)
    return;

  EXPECT_EQ(
    R"({"active":true,"counts":{"x":2,"y":-3},)" R"("id":-7,"label":"CBOR sample","origin":{"column":-2,"row":4},)" R"("reading":1.500000,"samples":[1,-2,300],"state":3})",
    libcbor_describe(*bytes));
}

TEST(cbor_interoperability, omnirefl_reads_libcbor_output) {
  const auto result =
    omni::cbor::deserialize(omni::type_t<document>{}, libcbor_encode_sample());

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;

  const auto expected = make_sample_doc();

  EXPECT_EQ(expected.id, result->id);
  EXPECT_EQ(expected.label, result->label);
  EXPECT_EQ(expected.active, result->active);
  EXPECT_DOUBLE_EQ(expected.reading, result->reading);
  EXPECT_EQ(expected.state, result->state);
  EXPECT_EQ(expected.origin.row, result->origin.row);
  EXPECT_EQ(expected.origin.column, result->origin.column);
  EXPECT_EQ(expected.samples, result->samples);
  EXPECT_EQ(expected.counts, result->counts);
}
#endif

} // namespace
