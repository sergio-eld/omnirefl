#include "model.hpp"

#include <omnirefl/cbor.hpp>

#include <gtest/gtest.h>

#include <limits>

#if defined(OMNI_CBOR_ORACLE)
#  include "libcbor_oracle.hpp"
#endif

namespace {

TEST(cbor_mapping, round_trips_nested_records_arrays_maps_and_enums) {
  const auto bytes = omni::cbor::serialize(cbor_models::sample());

  EXPECT_TRUE(bytes) << bytes.error();
  if (!bytes)
    return;

  const auto result =
    omni::cbor::deserialize(omni::type_t<cbor_models::document>{}, *bytes);

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;

  const auto expected = cbor_models::sample();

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
  omni::cbor::bytes value;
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
  EXPECT_EQ(std::string("\xa1\x65value\x19\x03\xe8", 10), *bytes);
}

TEST(cbor_mapping, reads_only_the_requested_input_view) {
  const auto encoded = omni::cbor::serialize(integer_record{42});

  EXPECT_TRUE(encoded);
  if (!encoded)
    return;

  const std::string framed = "prefix" + *encoded + "suffix";
  const auto result = omni::cbor::deserialize(omni::type_t<integer_record>{},
    omni::compat::string_view{framed.data() + 6, encoded->size()});

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(42, result->value);
}

TEST(cbor_mapping, accepts_half_single_and_double_precision_input) {
  const std::string prefix("\xa1\x65value", 7);
  for (const auto &number :
    {std::string("\xf9\x3e\x00", 3),
      std::string("\xfa\x3f\xc0\x00\x00", 5),
      std::string("\xfb\x3f\xf8\x00\x00\x00\x00\x00\x00", 9)}) {
    const auto result =
      omni::cbor::deserialize(omni::type_t<real_record>{}, prefix + number);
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
  const auto bytes = omni::cbor::serialize(
    binary_record{omni::cbor::bytes{std::string("\x00\xff", 2)}});

  EXPECT_TRUE(bytes);
  if (!bytes)
    return;

  const auto result =
    omni::cbor::deserialize(omni::type_t<binary_record>{}, *bytes);

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(std::string("\x00\xff", 2), result->value.value);
  EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<text_record>{}, *bytes));
  EXPECT_FALSE(omni::cbor::serialize(text_record{std::string("\xc0\x80", 2)}));
}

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
    std::string("\xa3\x65value\x01\x61x\x82\xa0\xf6\x65value\x02", 20));

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;

  EXPECT_EQ(2, result->value);
}

TEST(cbor_mapping, does_not_confuse_half_float_bits_with_a_boolean) {
  EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<boolean_record>{},
    std::string("\xa1\x65value\xf9\x00\x14", 10)));
}

TEST(cbor_mapping, rejects_every_truncated_prefix_of_a_record) {
  const auto encoded = omni::cbor::serialize(cbor_models::sample());

  EXPECT_TRUE(encoded) << encoded.error();
  if (!encoded)
    return;

  for (std::size_t cut = 0; cut < encoded->size(); ++cut) {
    SCOPED_TRACE(cut);
    EXPECT_FALSE(omni::cbor::deserialize(omni::type_t<cbor_models::document>{},
      encoded->substr(0, cut)));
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
  const std::string encoded = "\xa2\x61x"
    + std::string(omni::cbor::detail::nesting_limit - 1, '\x81')
    + "\xf6\x65value\x02";
  const auto result =
    omni::cbor::deserialize(omni::type_t<integer_record>{}, encoded);

  EXPECT_TRUE(result) << result.error();
  if (result)
    EXPECT_EQ(2, result->value);
}

TEST(cbor_mapping, bounds_unknown_field_nesting) {
  std::string encoded("\xa1\x61x", 3);
  encoded.append(omni::cbor::detail::nesting_limit + 1, '\x81');
  encoded += '\x00';
  const auto result =
    omni::cbor::deserialize(omni::type_t<integer_record>{}, encoded);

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

class malformed_cbor: public testing::TestWithParam<std::string> {};
TEST_P(malformed_cbor, rejects_invalid_documents_without_returning_a_record) {
  EXPECT_FALSE(
    omni::cbor::deserialize(omni::type_t<integer_record>{}, GetParam()));
}

INSTANTIATE_TEST_SUITE_P(wire,
  malformed_cbor,
  testing::Values(std::string{},
    std::string("\xa1", 1),
    std::string("\xa1\x65value\x19\x01", 9), // Truncated integer.
    std::string("\xa1\x65value\x1b\xff\xff\xff\xff\xff\xff\xff\xff",
      16), // Overflow.
    std::string("\xa1\x65value\x61x", 9), // Incorrect field kind.
    std::string("\xa0\x00", 2), // Trailing data.
    std::string("\xbf\xff", 2), // Indefinite map: outside the PoC subset.
    std::string("\xa1\x61x\x63\xed\xa0\x80", 7), // UTF-8 surrogate.
    std::string("\xa1\x61x\xf8\x14", 5), // Invalid simple-value encoding.
    std::string("\xa1\x61x\x5b\xff\xff\xff\xff\xff\xff\xff\xff", 12)));

#if defined(OMNI_CBOR_ORACLE)
TEST(cbor_interoperability, libcbor_reads_omnirefl_output) {
  const auto bytes = omni::cbor::serialize(cbor_models::sample());

  EXPECT_TRUE(bytes) << bytes.error();
  if (!bytes)
    return;

  EXPECT_EQ(
    R"({"active":true,"counts":{"x":2,"y":-3},)" R"("id":-7,"label":"CBOR sample","origin":{"column":-2,"row":4},)" R"("reading":1.500000,"samples":[1,-2,300],"state":3})",
    libcbor_describe(*bytes));
}

TEST(cbor_interoperability, omnirefl_reads_libcbor_output) {
  const auto result = omni::cbor::deserialize(
    omni::type_t<cbor_models::document>{},
    libcbor_encode_sample());

  EXPECT_TRUE(result) << result.error();
  if (!result)
    return;

  const auto expected = cbor_models::sample();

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
