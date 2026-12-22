/** Executable guide to the experimental CBOR mapper.
 * This guide uses C++20. The mapper supports C++11 and later.
 * Search for TEST(suite, topic), or use --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.deserialize_record - read bytes from nlohmann::json::to_cbor
 *     and check re-encoded output with nlohmann::json::from_cbor
 *   basics.dynamic_keys - store readings by sensor name in std::map
 *   basics.binary_and_text - binary values differ from UTF-8 text
 *   basics.optional_fields - null and omitted optional fields
 *
 * Advanced
 *   advanced.rename_key - read and write "reading" instead of "value"
 *   advanced.aliases - accept "value" from older devices
 *   advanced.cddl - publish the reader and writer wire contracts
 *   advanced.exclude_field - keep an account token out of the CBOR map
 *   advanced.validation - check bounds, range order and conflicting keys
 *
 * The examples show CBOR maps in JSON notation for readability. The guide
 * uses nlohmann JSON in oracle.cpp to convert between that notation and
 * CBOR bytes. Applications only need the CBOR example library.
 */

#include "oracle.hpp"

#include <omnirefl/cbor.hpp>
#include <omnirefl/extensions/expect.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

namespace models {

struct measurement {
  std::int32_t value;
};

struct report {
  std::map<std::string, int> readings;
};

struct binary_payload {
  std::vector<std::uint8_t> value;
};

struct optional_measurement {
  omni::compat::optional<int> value;
};

} // namespace models

/** A type tag selects the destination record. `omni::compat::expected` holds
 * the decoded value or an owned error string.
 *
 * `deserialize` borrows the encoded bytes only for the call. It accepts
 * a `omni::traits::byte_array_like` range such as `std::vector<std::uint8_t>`
 * or `std::span<const std::byte>`. If the bytes already live in a string, pass
 * a `std::string_view` or a `const std::string&` directly. The length includes
 * embedded zero bytes.
 *
 * Before C++14, replace `omni::type<T>` with `omni::type_t<T>{}`. */
TEST(basics, deserialize_record) {
  constexpr std::string_view document = R"({"value":42})";
  const std::vector<std::uint8_t> bytes = oracle::to_cbor(document);
  const omni::compat::expected result =
    omni::cbor::deserialize(omni::type<models::measurement>, bytes);

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(42, result->value);

  // Serialization returns an owning vector<uint8_t>. Use an independent
  // decoder to check the text-keyed map, including the integer value.
  const omni::compat::expected encoded = omni::cbor::serialize(*result);

  EXPECT_TRUE(encoded);
  if (encoded)
    EXPECT_EQ(document, oracle::from_cbor(*encoded));

  const omni::compat::expected truncated = omni::cbor::deserialize(
    omni::type<models::measurement>,
    std::span{bytes}.first(1));

  EXPECT_FALSE(truncated);
  if (!truncated) {
    EXPECT_EQ("expected a complete record map", truncated.error());
  }
}

/** The record fixes the key "readings". The nested map takes its sensor
 * names from the document. CBOR also supports integer and enum keys here,
 * but the JSON oracle needs text keys. */
TEST(basics, dynamic_keys) {
  constexpr std::string_view document = R"({"readings":{"hall":21,"roof":8}})";
  const std::vector<std::uint8_t> bytes = oracle::to_cbor(document);
  const omni::compat::expected result =
    omni::cbor::deserialize(omni::type<models::report>, bytes);

  ASSERT_TRUE(result);
  const std::map<std::string, int> expected{{"hall", 21}, {"roof", 8}};
  EXPECT_EQ(expected, result->readings);

  const omni::compat::expected encoded = omni::cbor::serialize(*result);
  ASSERT_TRUE(encoded);
  EXPECT_EQ(document, oracle::from_cbor(*encoded));
}

/** std::string fields hold UTF-8 text. Contiguous uint8_t and std::byte
 * ranges encode as byte strings, including embedded zero bytes. Other vectors
 * such as vector<int> encode as arrays. Decode into a vector or an exact-size
 * std::array. A span may supply input or a field to serialize. */
TEST(basics, binary_and_text) {
  const models::binary_payload source{.value = {0, 0xff}};
  const omni::compat::expected encoded = omni::cbor::serialize(source);

  EXPECT_TRUE(encoded);
  if (encoded)
    EXPECT_EQ(source.value, oracle::binary_value(*encoded));
}

/** Null and omitted optional fields both produce a disengaged optional here.
 * Omitted fields keep their enclosing Record{} member defaults. A present
 * nested map instead starts from that nested type's own defaults. */
TEST(basics, optional_fields) {
  const omni::compat::expected absent = omni::cbor::deserialize(
    omni::type<models::optional_measurement>,
    oracle::to_cbor("{}"));
  const omni::compat::expected null = omni::cbor::deserialize(
    omni::type<models::optional_measurement>,
    oracle::to_cbor(R"({"value":null})"));

  EXPECT_TRUE(absent);
  EXPECT_TRUE(null);
  if (absent) {
    EXPECT_FALSE(absent->value);
  }

  if (null) {
    EXPECT_FALSE(null->value);
  }
}

/** By default, the C++ field `measurement::value` becomes the CBOR map key
 * "value". A device that uses "reading" instead needs a name override
 * for both reading and writing.
 *
 * A record policy tells CBOR how to map the fields of one C++ record.
 * Start with the default rules and change only the key names. Each `.tdm_`
 * call returns a copy with the specified setting updated. */
namespace device {

// Before C++20, use OMNI_META_STRING("value") for a compile-time name.
// See tests/policy.cpp for the C++11 spelling.
constexpr auto value = omni::nttp_string<"value">{};
constexpr auto reading = omni::nttp_string<"reading">{};

// std::tuple{std::pair{a, b}} deduces a tuple of two elements.
// std::make_tuple keeps the pair intact as the table's single entry.
constexpr auto measurement_policy =
  omni::mapping::record_policy
    .tdm_name_overrides([](auto /*previous*/) {
      return std::make_tuple(std::pair{value, reading});
    });

// CBOR asks for a policy for each record it encounters, including nested
// records. Change only measurement and keep the defaults for other types.
constexpr auto select_policy = []<typename T>(omni::type_t<T> type) {
  if constexpr (std::is_same_v<T, models::measurement>)
    return measurement_policy;
  else
    return omni::cbor::select_policy(type);
};

} // namespace device

/** Give the reader and writer the same rules. The default operations in
 * `basics.deserialize_record` still use "value". For the C++11 spelling
 * with `.tdm_select_policy`, see tests/policy.cpp. */
TEST(advanced, rename_key) {
  const omni::cbor::deserialize_t read{.select_policy = device::select_policy};
  const omni::cbor::serialize_t write{.select_policy = device::select_policy};

  const omni::compat::expected result =
    read(omni::type<models::measurement>, oracle::to_cbor(R"({"reading":42})"));

  EXPECT_TRUE(result);
  if (!result)
    return;

  EXPECT_EQ(42, result->value);

  const omni::compat::expected encoded = write(*result);

  EXPECT_TRUE(encoded);
  if (encoded)
    EXPECT_EQ(R"({"reading":42})", oracle::from_cbor(*encoded));
}

/** An alias adds a spelling for input only. Keep writing "reading" but
 * also accept "value" from older devices. The table key is the C++ field
 * name, even when its wire name has changed. */
namespace device {

constexpr auto accept_legacy_keys = []<typename T>(omni::type_t<T> type) {
  if constexpr (std::is_same_v<T, models::measurement>) {
    return measurement_policy.tdm_aliases_by_name([](auto /*previous*/) {
      return std::make_tuple(std::pair{value, std::tuple{value}});
    });
  } else {
    return omni::cbor::select_policy(type);
  }
};

} // namespace device

TEST(advanced, aliases) {
  const omni::cbor::deserialize_t read{
    .select_policy = device::accept_legacy_keys};
  const omni::compat::expected result =
    read(omni::type<models::measurement>, oracle::to_cbor(R"({"value":42})"));

  EXPECT_TRUE(result);
  if (result)
    EXPECT_EQ(42, result->value);
}

/** CDDL describes which CBOR items a peer can send or receive. Render it
 * directly from the configured operations so their key names stay in sync.
 * The reader accepts an omitted measurement (initialized to zero) or one
 * spelling of its key. The writer always emits "reading". */
TEST(advanced, cddl) {
  const omni::cbor::deserialize_t read{
    .select_policy = device::accept_legacy_keys};
  const omni::cbor::serialize_t write{
    .select_policy = device::accept_legacy_keys};
  constexpr auto type = omni::type<models::measurement>;

  const omni::compat::expected input = read.render_cddl(type);
  const omni::compat::expected output = write.render_cddl(type);

  ASSERT_TRUE(input);
  ASSERT_TRUE(output);
  EXPECT_EQ(R"cddl(root = {
  ? ("reading" / "value") ^ => -2147483648..2147483647,
}
)cddl",
    *input);
  EXPECT_EQ(R"cddl(root = {
  "reading": -2147483648..2147483647,
}
)cddl",
    *output);

  const omni::compat::expected open =
    read.render_cddl(type, omni::cbor::unknown_policy::allow);
  const omni::compat::expected encoded =
    write(models::measurement{.value = 42});

  ASSERT_TRUE(open);
  ASSERT_TRUE(encoded);
  oracle::save_cddl_examples(*input, *output, *open, *encoded);
}

struct account {
  std::string name;
  std::string token;
};

/** Keep the token local. The writer omits it and the reader treats it
 * like any other unknown key. By default this rejects the document.
 * Pass unknown_policy::allow to skip unknown keys throughout the document. */
TEST(advanced, exclude_field) {
  constexpr auto public_account =
    omni::mapping::record_policy.tdm_filter_fields([](auto /*previous*/) {
      // Match the C++ field name at compile time. Negation keeps every
      // field except token, regardless of the value stored in the account.
      return !omni::fn::field_name.equals(omni::nttp_string<"token">{});
    });

  // This document contains just one record type, so the selector always
  // returns the same policy.
  const auto select = omni::fn::constant(public_account);
  const omni::cbor::serialize_t write{.select_policy = select};
  const omni::cbor::deserialize_t read{.select_policy = select};

  const omni::compat::expected encoded =
    write(account{.name = "Ada", .token = "private"});

  EXPECT_TRUE(encoded);
  if (encoded)
    EXPECT_EQ(R"({"name":"Ada"})", oracle::from_cbor(*encoded));

  const std::vector<std::uint8_t> input =
    oracle::to_cbor(R"({"name":"Ada","token":"untrusted"})");

  EXPECT_FALSE(read(omni::type<account>, input));

  const omni::compat::expected result =
    read(omni::type<account>, input, omni::cbor::unknown_policy::allow);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ("Ada", result->name);
    EXPECT_TRUE(result->token.empty());
  }
}

namespace validation {

using namespace std::string_view_literals;

struct range {
  std::int32_t begin;
  std::int32_t end;

  bool operator==(const range &) const = default;
};

struct schedule {
  std::vector<range> windows;

  bool operator==(const schedule &) const = default;
};

// A field check sees one number. The finalizer receives the complete range
// so it can compare the two endpoints.
auto ordered(range v) -> omni::compat::expected<range, std::string_view> {
  if (v.end < v.begin)
    return omni::compat::unexpected{"reversed range"sv};
  return v;
}

// Check every range, including each element of schedule::windows.
constexpr auto select_policy = []<typename T>(omni::type_t<T> type) {
  if constexpr (std::is_same_v<T, range>) {
    return omni::mapping::record_policy
      .tdm_validate_fields([](auto) {
        return omni::mapping::validators_dict(
          std::pair{"begin"sv, omni::fn::expect::non_negative},
          std::pair{"end"sv, omni::fn::expect::non_negative});
      })
      .tdm_finalize([](auto) { return ordered; });
  } else {
    return omni::cbor::select_policy(type);
  }
};

} // namespace validation

/** Reject negative endpoints and ranges that end before they begin.
 * After decoding, `.validate_fields` checks each endpoint, then `.finalize`
 * checks their order. Both return `expected<T, Error>`. Serialization skips
 * these checks, so we can use it to construct invalid input below. */
TEST(advanced, validation) {
  const omni::cbor::deserialize_t deserialize{
    .select_policy = validation::select_policy};

  // CDDL captures the two non-negative bounds. Comparing the endpoints
  // still requires the C++ finalizer.
  const omni::compat::expected schema =
    deserialize.render_cddl(omni::type<validation::schedule>);

  ASSERT_TRUE(schema);
  EXPECT_NE(std::string::npos,
    schema->find(R"("begin": (-2147483648..2147483647) .ge 0)"));
  EXPECT_NE(std::string::npos,
    schema->find(R"("end": (-2147483648..2147483647) .ge 0)"));

  const validation::schedule source{.windows = {{.begin = 2, .end = 7}}};
  const omni::compat::expected encoded = omni::cbor::serialize(source);

  EXPECT_TRUE(encoded);
  if (!encoded)
    return;

  EXPECT_EQ(source, deserialize(omni::type<validation::schedule>, *encoded));

  const omni::compat::expected negative = deserialize(
    omni::type<validation::range>,
    oracle::to_cbor(R"({"begin":-1})"));

  EXPECT_FALSE(negative);
  if (!negative)
    EXPECT_EQ("begin: below minimum", negative.error());

  const omni::compat::expected reversed = omni::cbor::serialize(
    validation::schedule{.windows = {{.begin = 7, .end = 2}}});

  EXPECT_TRUE(reversed);
  if (!reversed)
    return;

  const omni::compat::expected result =
    deserialize(omni::type<validation::schedule>, *reversed);

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("reversed range", result.error());
  }

  // A name conflict fails during decoding, before any field validator runs.
  // Use the measurement policy from advanced.aliases.
  const omni::cbor::deserialize_t read{
    .select_policy = device::accept_legacy_keys};
  const omni::compat::expected conflict = read(omni::type<models::measurement>,
    oracle::to_cbor(R"({"reading":1,"value":2})"));

  EXPECT_FALSE(conflict);
  if (!conflict)
    EXPECT_EQ("conflicting CBOR field spellings", conflict.error());
}
