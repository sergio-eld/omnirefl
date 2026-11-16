/** Executable CBOR mapping guide.
 * The interface supports C++11 and later; examples use C++20 for brevity.
 * Search for TEST(suite, topic), or select it with --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.deserialize_record - decoded values and errors
 *   basics.serialize_record - encode a record as a CBOR map
 *   basics.binary_and_text - explicit bytes differ from UTF-8 text
 *   basics.optional_fields - null and absent fields
 *   basics.core_functions - call the underlying mapping operations directly
 */

#include <omnirefl/cbor.hpp>

#include <gtest/gtest.h>

#include <string>

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about GTest conditionals inside unbraced assertion guards.
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-else"
#endif

namespace {

struct measurement {
  int value;
};

/** A type tag selects the destination record. expected holds the decoded value
 * on success, or an error string on failure. */
TEST(basics, deserialize_record) {
  // C++11: omni::type_t<measurement>{} supplies the equivalent type tag.
  const auto result = omni::cbor::deserialize(omni::type<measurement>,
    std::string{"\xa1\x65value\x18\x2a", 9}); //< {"value": 42}.

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(42, result->value);
}

/** Record fields are written as text-keyed map entries. Encoding returns an
 * owning byte string; the original record is not retained. */
TEST(basics, serialize_record) {
  const auto encoded = omni::cbor::serialize(measurement{.value = 42});

  EXPECT_TRUE(encoded);
  if (encoded)
    EXPECT_EQ((std::string{"\xa1\x65value\x18\x2a", 9}), *encoded);
}

struct binary_payload {
  omni::cbor::bytes value;
};

/** std::string means UTF-8 text. cbor::bytes carries arbitrary binary data,
 * including zero bytes and byte sequences that are not valid UTF-8. */
TEST(basics, binary_and_text) {
  const binary_payload source{.value = {.value = std::string{"\0\xff", 2}}};
  const auto encoded = omni::cbor::serialize(source);

  EXPECT_TRUE(encoded);
  if (encoded)
    EXPECT_EQ((std::string{"\xa1\x65value\x42\0\xff", 10}), *encoded);
}

struct optional_measurement {
  omni::compat::optional<int> value;
};

/** Null and omitted optional fields both produce a disengaged optional.
 * Missing fields retain their value-initialized defaults in this subset. */
TEST(basics, optional_fields) {
  const auto absent = omni::cbor::deserialize(omni::type<optional_measurement>,
    std::string{"\xa0", 1});
  const auto null = omni::cbor::deserialize(omni::type<optional_measurement>,
    std::string{"\xa1\x65value\xf6", 8});

  EXPECT_TRUE(absent);
  EXPECT_TRUE(null);
  if (absent)
    EXPECT_FALSE(absent->value);
  if (null)
    EXPECT_FALSE(null->value);
}

/** The default callable objects delegate to core operations. The explicit
 * form is useful when composing encoding or decoding with other steps. */
TEST(basics, core_functions) {
  const auto encoded = omni::cbor::core::serialize(measurement{.value = 42});
  EXPECT_TRUE(encoded);
  if (!encoded)
    return;

  const auto decoded = omni::cbor::core::deserialize(
    omni::type<measurement>, *encoded);

  EXPECT_TRUE(decoded);
  if (decoded)
    EXPECT_EQ(42, decoded->value);
}

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
