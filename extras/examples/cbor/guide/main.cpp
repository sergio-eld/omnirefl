/** Executable guide to the experimental CBOR mapper.
 * Examples use C++20; the interface supports C++11 and later.
 * Search for TEST(suite, topic), or use --gtest_filter=suite.topic.
 *
 * Basics
 *   basics.deserialize_record - decoded values and owned errors
 *   basics.serialize_record - canonical field names in a definite CBOR map
 *   basics.binary_and_text - binary values differ from UTF-8 text
 *   basics.optional_fields - null and omitted optional fields
 *
 * Advanced
 *   advanced.shared_policy - shared field selection and accepted aliases
 *   advanced.alias_conflicts - distinct spellings versus identical duplicates
 *   advanced.validation - field checks and nested record finalizers
 *
 * The mapper supports definite-length items. Semantic tags on mapped fields,
 * custom byte mappings, and indefinite-length output are not implemented.
 * Encoding preserves float width and is not canonical CBOR. Expected-returning
 * validators are supported; retaining successful warnings requires a shared
 * diagnostics contract. Runtime validation is separate from wire decoding.
 */

#include <omnirefl/cbor.hpp>
#include <omnirefl/extensions/expect.hpp>

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

namespace models {

struct measurement {
  int value;
};

struct binary_payload {
  omni::cbor::bytes value;
};

struct optional_measurement {
  omni::compat::optional<int> value;
};

} // namespace models

/** A type tag selects the destination record. expected contains the decoded
 * value or an owned error string. Input bytes are borrowed only for the call.
 * Before C++14, replace omni::type<T> with omni::type_t<T>{}. */
TEST(basics, deserialize_record) {
  const auto result = omni::cbor::deserialize(omni::type<models::measurement>,
    std::string{"\xa1\x65value\x18\x2a", 9}); //< {"value": 42}.

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(42, result->value);
  }

  const auto truncated = omni::cbor::deserialize(
    omni::type<models::measurement>,
    std::string{"\xa1", 1});

  EXPECT_FALSE(truncated);
  if (!truncated) {
    EXPECT_EQ("expected a complete record map", truncated.error());
  }
}

/** Record fields become text-keyed map entries. Encoding returns owned bytes
 * without retaining the original record. The default operations share the
 * default record policy, excluding static members and functions. */
TEST(basics, serialize_record) {
  const auto encoded = omni::cbor::serialize(models::measurement{.value = 42});

  EXPECT_TRUE(encoded);
  if (encoded) {
    EXPECT_EQ((std::string{"\xa1\x65value\x18\x2a", 9}), *encoded);
  }
}

/** std::string means UTF-8 text. cbor::bytes carries arbitrary binary data,
 * including zero bytes and byte sequences that are not valid UTF-8. */
TEST(basics, binary_and_text) {
  const models::binary_payload source{
    .value = {.value = std::string{"\0\xff", 2}}};
  const auto encoded = omni::cbor::serialize(source);

  EXPECT_TRUE(encoded);
  if (encoded) {
    EXPECT_EQ((std::string{"\xa1\x65value\x42\0\xff", 10}), *encoded);
  }
}

/** Null and omitted optional fields both produce a disengaged optional here.
 * Omitted fields keep their enclosing Record{} member defaults. A present
 * nested map instead starts from that nested type's own defaults. */
TEST(basics, optional_fields) {
  const auto absent = omni::cbor::deserialize(
    omni::type<models::optional_measurement>,
    std::string{"\xa0", 1});
  const auto null = omni::cbor::deserialize(
    omni::type<models::optional_measurement>,
    std::string{"\xa1\x65value\xf6", 8});

  EXPECT_TRUE(absent);
  EXPECT_TRUE(null);
  if (absent) {
    EXPECT_FALSE(absent->value);
  }

  if (null) {
    EXPECT_FALSE(null->value);
  }
}

namespace public_view {

struct account {
  int id;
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

constexpr auto account_policy =
  omni::mapping::record_policy
    .tdm_filter_fields([](auto) { return reflected_scope::public_fields; })
    .tdm_aliases_by_name([](auto) {
      return std::make_tuple(std::pair{OMNI_META_STRING("id"),
        std::tuple{OMNI_META_STRING("legacy")}});
    });

constexpr auto select_policy = []<typename T>(omni::type_t<T> type) {
  if constexpr (std::is_same_v<T, account>)
    return account_policy;
  else
    return omni::cbor::select_policy(type);
};

} // namespace public_view

/** `.select_policy` selects a shared mapping::record_policy_t for each
 * record type, including records reached through vectors, maps, and optionals.
 * CBOR needs no extra numbering policy: records already have text keys.
 * The same selector configures both operations, with the same shared policy
 * usable by other protocols. By default, CBOR uses the C++ name as the key.
 * Set name_overrides to change both input and output. To continue accepting
 * the C++ name after renaming, list it as an alias.
 * Use static string tokens for both the C++ key and each alias.
 *
 * C++20 designated initialization binds the selector directly. In C++11
 * and later, use .tdm_select_policy with an updater returning the selector.
 * Custom selectors delegate unmatched types to `omni::cbor::select_policy`.
 *
 * Before C++14, name the filter and updater callables as structs as well;
 * tests/policy.cpp provides executable C++11 equivalents. Typed name tokens
 * avoid string-view constant-expression restrictions in that language version.
 */
TEST(advanced, shared_policy) {
  const omni::cbor::serialize_t serialize{
    .select_policy = public_view::select_policy};
  const auto deserialize = omni::cbor::deserialize.tdm_select_policy([](auto) {
    return public_view::select_policy;
  });
  const public_view::account source{.id = 7, .name = "Ada", .token = "private"};

  EXPECT_EQ((std::string{"\xa2\x62id\x07\x64name\x63" "Ada", 14}),
    serialize(source));
  const auto result = deserialize(omni::type<public_view::account>,
    std::string{"\xa2\x66legacy\x07\x64name\x63" "Ada", 18});

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(7, result->id);
    EXPECT_EQ("Ada", result->name);
    EXPECT_EQ("", result->token);
  }
}

/** This mapper rejects distinct spellings resolving to the same selected
 * writable field. That is its alias-conflict policy, not a CBOR requirement.
 * Identical duplicate keys retain the last value. A duplicate nested record
 * replaces the previous record; it does not merge their missing members. */
TEST(advanced, alias_conflicts) {
  const auto deserialize = omni::cbor::deserialize.tdm_select_policy([](auto) {
    return public_view::select_policy;
  });
  const auto conflict = deserialize(omni::type<public_view::account>,
    std::string{"\xa2\x62id\x01\x66legacy\x02", 13});

  EXPECT_FALSE(conflict);
  if (!conflict) {
    EXPECT_EQ("conflicting CBOR field spellings", conflict.error());
  }

  const auto duplicate = deserialize(omni::type<public_view::account>,
    std::string{"\xa2\x62id\x01\x62id\x02", 9});

  EXPECT_TRUE(duplicate);
  if (duplicate) {
    EXPECT_EQ(2, duplicate->id);
  }
}

namespace validation {

using namespace std::string_view_literals;

struct range {
  int begin;
  int end;

  bool operator==(const range &) const = default;
};

struct schedule {
  std::vector<range> windows;

  bool operator==(const schedule &) const = default;
};

auto ordered(range v) -> omni::compat::expected<range, std::string_view> {
  if (v.end < v.begin)
    return omni::compat::unexpected{"reversed range"sv};
  return v;
}

constexpr auto select_policy = []<typename T>(omni::type_t<T> type) {
  if constexpr (std::is_same_v<T, range>) {
    return omni::mapping::record_policy
      .tdm_validate_fields([](auto) {
        return std::tuple{
          std::tuple{"begin"sv, omni::fn::expect::non_negative},
          std::tuple{"end"sv, omni::fn::expect::non_negative},
        };
      })
      .tdm_finalize([](auto) { return ordered; });
  } else {
    return omni::cbor::select_policy(type);
  }
};

} // namespace validation

/** Shared field validators and finalizers preserve values and return
 * expected<T, Error>. Use built-in expectations for numeric constraints
 * and return string-like errors for custom diagnostics.
 * The complete root decodes before validation of surviving values. Earlier
 * malformed/type-incompatible input still fails during decoding. Field checks
 * see omitted defaults; optionals recurse only when engaged, while their own
 * field validator can check absence. Nonassignable fields retain defaults
 * without individual validation. Serialization does not invoke validators. */
TEST(advanced, validation) {
  const auto deserialize = omni::cbor::deserialize.tdm_select_policy([](auto) {
    return validation::select_policy;
  });
  const validation::schedule source{.windows = {{.begin = 2, .end = 7}}};
  const auto encoded = omni::cbor::serialize(source);

  EXPECT_TRUE(encoded);
  if (!encoded)
    return;

  EXPECT_EQ(source, deserialize(omni::type<validation::schedule>, *encoded));

  const auto negative = deserialize(omni::type<validation::range>,
    "\xa1\x65" "begin" "\x20");

  EXPECT_FALSE(negative);
  if (!negative)
    EXPECT_EQ("begin: below minimum", negative.error());

  const auto reversed = omni::cbor::serialize(
    validation::schedule{.windows = {{.begin = 7, .end = 2}}});

  EXPECT_TRUE(reversed);
  if (!reversed)
    return;

  const auto result = deserialize(omni::type<validation::schedule>, *reversed);

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("reversed range", result.error());
  }
}
