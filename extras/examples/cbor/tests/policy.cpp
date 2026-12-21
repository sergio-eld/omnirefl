#include <omnirefl/cbor.hpp>
#include <omnirefl/extensions/expect.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#if defined(OMNI_CBOR_ORACLE)
#  include "libcbor_oracle.hpp"
#endif

namespace {

struct pair_record {
  int left;
  int right;
};

struct nested_record {
  pair_record value;
};

TEST(cbor_mapping, replaces_duplicate_nested_records_without_merging) {
  const auto result = omni::cbor::deserialize(omni::type_t<nested_record>{},
    omni::compat::string_view{
      "\xa2\x65value\xa1\x64left\x01" "\x65value\xa1\x65right\x02",
      28});

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(0, result->value.left);
    EXPECT_EQ(2, result->value.right);
  }
}

namespace cbor_test_models {

struct profile {
  int id;
  int *secret; // Intentionally unsupported: filtering must precede codec use.
};

struct directory {
  std::vector<profile> rows;
  std::map<std::string, profile> named;
  omni::compat::optional<profile> extra;
};

const auto public_fields =
  omni::fn::constant(!omni::fn::field_name.equals(OMNI_META_STRING("secret")));

const auto profile_aliases =
  omni::fn::constant(std::make_tuple(std::make_pair(OMNI_META_STRING("id"),
    std::make_tuple(OMNI_META_STRING("legacy"), OMNI_META_STRING("old")))));

struct public_selector {
  template <typename T>
  constexpr auto operator()(omni::type_t<T> type) const
    -> decltype(omni::cbor::select_policy(type)) {
    return omni::cbor::select_policy(type);
  }

  auto operator()(omni::type_t<profile>) const
    -> decltype(omni::mapping::record_policy.tdm_filter_fields(public_fields)
        .tdm_aliases_by_name(profile_aliases)) {
    return omni::mapping::record_policy.tdm_filter_fields(public_fields)
      .tdm_aliases_by_name(profile_aliases);
  }
};

struct window {
  int begin;
  int end;
  std::string label;
};

struct windows {
  std::map<std::string, window> values;
};

const auto field_checks = omni::fn::constant(omni::mapping::validators_dict(
  std::make_pair(OMNI_META_STRING("begin"), omni::fn::expect::non_negative),
  std::make_pair(OMNI_META_STRING("end"), omni::fn::expect::non_negative)));

auto ordered(window v) -> omni::compat::expected<window, std::string> {
  if (v.end < v.begin)
    return omni::compat::unexpected<std::string>{"reversed window"};
  return v;
}

const auto window_policy =
  omni::mapping::record_policy.tdm_validate_fields(field_checks)
    .tdm_finalize(omni::fn::constant(&ordered));

struct checked_selector {
  template <typename T>
  constexpr auto operator()(omni::type_t<T> type) const
    -> decltype(omni::cbor::select_policy(type)) {
    return omni::cbor::select_policy(type);
  }

  auto operator()(omni::type_t<window>) const -> decltype(window_policy) {
    return window_policy;
  }
};

struct required_window {
  omni::compat::optional<window> value;
};

auto require_present(omni::compat::optional<window> v)
  -> omni::compat::expected<omni::compat::optional<window>, std::string> {
  if (!v)
    return omni::compat::unexpected<std::string>{"window is required"};
  return v;
}

const auto required_policy = omni::mapping::record_policy.tdm_validate_fields(
  omni::fn::constant(omni::mapping::validators_dict(
    std::make_pair(OMNI_META_STRING("value"), &require_present))));

struct required_selector: checked_selector {
  using checked_selector::operator();

  auto operator()(omni::type_t<required_window>) const
    -> decltype(required_policy) {
    return required_policy;
  }
};

} // namespace cbor_test_models

TEST(cbor_policy, filters_fields_and_writes_the_selected_map_count) {
  auto write = omni::cbor::serialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::public_selector>{});
  const auto copied = write;
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::public_selector>{});
  const std::vector<std::uint8_t> bytes{0xa1, 0x62, 'i', 'd', 7};

  EXPECT_EQ(bytes, copied(cbor_test_models::profile{7, nullptr}));

  const auto result = read(omni::type_t<cbor_test_models::profile>{},
    omni::compat::string_view{"\xa1\x66legacy\x07", 9});

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(7, result->id);
    EXPECT_EQ(nullptr, result->secret);
  }
}

TEST(cbor_policy, applies_nested_policies_through_containers_and_optionals) {
  const auto write = omni::cbor::serialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::public_selector>{});
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::public_selector>{});
  const auto schema =
    read.render_cddl(omni::type_t<cbor_test_models::directory>{});
  ASSERT_TRUE(schema);
  EXPECT_NE(std::string::npos, schema->find(R"("rows": [* record1])"));
  EXPECT_NE(std::string::npos,
    schema->find(R"key(("id" / "legacy" / "old"))key"));
  EXPECT_EQ(std::string::npos, schema->find("secret"));

  // {"rows": [{"secret": 1}]} contains a filtered field in a nested record.
  const omni::compat::string_view extra{"\xa1\x64rows\x81\xa1\x66secret\x01",
    16};
  const auto type = omni::type_t<cbor_test_models::directory>{};
  const auto rejected = read(type, extra);

  ASSERT_FALSE(rejected);
  EXPECT_NE(std::string::npos, rejected.error().find("secret"));
  EXPECT_TRUE(read(type, extra, omni::cbor::unknown_policy::allow));

  const cbor_test_models::directory source{{{1, nullptr}},
    {{"k", {2, nullptr}}},
    omni::compat::make_optional<cbor_test_models::profile>(
      cbor_test_models::profile{3, nullptr})};
  const omni::compat::string_view bytes{
    "\xa3\x64rows\x81\xa1\x62id\x01"
    "\x65named\xa1\x61k\xa1\x62id\x02"
    "\x65"
    "extra"
    "\xa1\x62id\x03",
    37};
  const auto encoded = write(source);

  EXPECT_EQ(std::vector<std::uint8_t>(bytes.begin(), bytes.end()), encoded);

  const auto result = read(omni::type_t<cbor_test_models::directory>{}, bytes);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(1u, result->rows.size());
    if (result->rows.size() == 1) {
      EXPECT_EQ(1, result->rows.front().id);
      EXPECT_EQ(nullptr, result->rows.front().secret);
    }
    EXPECT_EQ(1u, result->named.size());
    if (result->named.count("k")) {
      EXPECT_EQ(2, result->named.at("k").id);
      EXPECT_EQ(nullptr, result->named.at("k").secret);
    }
    EXPECT_TRUE(result->extra);
    if (result->extra) {
      EXPECT_EQ(3, result->extra->id);
      EXPECT_EQ(nullptr, result->extra->secret);
    }
  }
#if defined(OMNI_CBOR_ORACLE)
  if (encoded) {
    EXPECT_EQ(R"({"extra":{"id":3},"named":{"k":{"id":2}},"rows":[{"id":1}]})",
      libcbor_describe(*encoded));
  }
#endif
}

struct spelling_case {
  std::string name; // Individually launchable input ordering.
  omni::compat::string_view input; // Two keys that select the same C++ member.
};

class cbor_alias_conflicts: public testing::TestWithParam<spelling_case> {};

TEST_P(cbor_alias_conflicts, rejects_distinct_spellings_for_one_field) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::public_selector>{});
  const auto result =
    read(omni::type_t<cbor_test_models::profile>{}, GetParam().input);

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("conflicting CBOR field spellings", result.error());
  }
}

INSTANTIATE_TEST_SUITE_P(mapping,
  cbor_alias_conflicts,
  testing::Values(
    spelling_case{"CanonicalThenAlias",
      omni::compat::string_view{"\xa2\x62id\x01\x66legacy\x02", 13}},
    spelling_case{"AliasThenCanonical",
      omni::compat::string_view{"\xa2\x66legacy\x01\x62id\x02", 13}},
    spelling_case{"TwoAliases",
      omni::compat::string_view{"\xa2\x66legacy\x01\x63old\x02", 14}}),
  [](const testing::TestParamInfo<spelling_case> &row) {
    return row.param.name;
  });

class cbor_identical_keys: public testing::TestWithParam<spelling_case> {};

TEST_P(cbor_identical_keys, retains_the_last_value_of_the_same_spelling) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::public_selector>{});
  const auto result =
    read(omni::type_t<cbor_test_models::profile>{}, GetParam().input);

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(2, result->id);
  }
}

INSTANTIATE_TEST_SUITE_P(mapping,
  cbor_identical_keys,
  testing::Values(
    spelling_case{"Canonical",
      omni::compat::string_view{"\xa2\x62id\x01\x62id\x02", 9}},
    spelling_case{"Alias",
      omni::compat::string_view{"\xa2\x66legacy\x01\x66legacy\x02", 17}}),
  [](const testing::TestParamInfo<spelling_case> &row) {
    return row.param.name;
  });

struct nested_defaults {
  pair_record value{7, 9};
};

TEST(cbor_mapping, distinguishes_absent_from_present_nested_defaults) {
  const auto absent = omni::cbor::deserialize(omni::type_t<nested_defaults>{},
    omni::compat::string_view{"\xa0", 1});
  const auto present = omni::cbor::deserialize(omni::type_t<nested_defaults>{},
    omni::compat::string_view{"\xa1\x65value\xa0", 8});

  EXPECT_TRUE(absent);
  if (absent) {
    EXPECT_EQ(7, absent->value.left);
    EXPECT_EQ(9, absent->value.right);
  }

  EXPECT_TRUE(present);
  if (present) {
    EXPECT_EQ(0, present->value.left);
    EXPECT_EQ(0, present->value.right);
  }
}

TEST(cbor_validation, checks_only_the_surviving_field_value) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::checked_selector>{});
  const auto result = read(omni::type_t<cbor_test_models::window>{},
    omni::compat::string_view{
      "\xa3\x65" "begin" "\x20\x65" "begin" "\x02" "\x63" "end" "\x04",
      20});

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(2, result->begin);
    EXPECT_EQ(4, result->end);
    EXPECT_EQ("", result->label);
  }
}

TEST(cbor_validation, still_rejects_an_overwritten_value_of_the_wrong_type) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::checked_selector>{});
  const auto result = read(omni::type_t<cbor_test_models::window>{},
    omni::compat::string_view{
      "\xa3\x65" "begin" "\x61x\x65" "begin" "\x02" "\x63" "end" "\x04",
      21});

  EXPECT_FALSE(result);
  if (!result) {
    EXPECT_EQ("expected an integer within the field's range", result.error());
  }
}

TEST(cbor_validation, checks_only_the_winning_nested_map_entry) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::checked_selector>{});
  const auto result = read(omni::type_t<cbor_test_models::windows>{},
    omni::compat::string_view{
      "\xa1\x66values\xa2\x61k\xa1\x65" "begin" "\x05" "\x61k\xa2\x65" "begin" "\x02\x63" "end" "\x07",
      34});

  EXPECT_TRUE(result);
  if (result) {
    EXPECT_EQ(1u, result->values.size());
    if (result->values.count("k")) {
      EXPECT_EQ(2, result->values.at("k").begin);
      EXPECT_EQ(7, result->values.at("k").end);
    }
  }
}

TEST(cbor_validation, returns_field_and_record_errors) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::checked_selector>{});
  const auto negative = read(omni::type_t<cbor_test_models::window>{},
    omni::compat::string_view{"\xa1\x65" "begin" "\x20", 8});

  EXPECT_FALSE(negative);
  if (!negative) {
    EXPECT_EQ("begin: below minimum", negative.error());
  }

  const auto reversed = read(omni::type_t<cbor_test_models::window>{},
    omni::compat::string_view{"\xa2\x65" "begin" "\x05\x63" "end" "\x02", 13});

  EXPECT_FALSE(reversed);
  if (!reversed) {
    EXPECT_EQ("reversed window", reversed.error());
  }
}

TEST(cbor_validation, distinguishes_missing_null_and_present_optional_values) {
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<cbor_test_models::required_selector>{});
  const auto absent = read(omni::type_t<cbor_test_models::required_window>{},
    omni::compat::string_view{"\xa0", 1});

  EXPECT_FALSE(absent);
  if (!absent) {
    EXPECT_EQ("window is required", absent.error());
  }

  const auto null = read(omni::type_t<cbor_test_models::required_window>{},
    omni::compat::string_view{"\xa1\x65value\xf6", 8});

  EXPECT_FALSE(null);
  if (!null) {
    EXPECT_EQ("window is required", null.error());
  }

  const auto present = read(omni::type_t<cbor_test_models::required_window>{},
    omni::compat::string_view{"\xa1\x65value\xa0", 8});

  EXPECT_TRUE(present);
  if (present) {
    EXPECT_TRUE(present->value);
    if (present->value) {
      EXPECT_EQ(0, present->value->begin);
      EXPECT_EQ(0, present->value->end);
    }
  }
}

struct reading {
  omni::compat::optional<int> value;
};

TEST(cbor_policy, uses_external_keys_and_defaults_only_missing_fields) {
  const auto key = OMNI_META_STRING("value");
  const auto policy =
    omni::mapping::record_policy
      .tdm_name_overrides(omni::fn::constant(
        std::make_tuple(std::make_pair(key, OMNI_META_STRING("v")))))
      .tdm_aliases_by_name(omni::fn::constant(std::make_tuple(
        std::make_pair(key, std::make_tuple(OMNI_META_STRING("old"))))))
      .tdm_keep_nulls(omni::fn::constant(false))
      .tdm_defaults_by_name(omni::fn::constant(omni::mapping::defaults_dict(
        std::make_pair(key, omni::fn::constant(9)))));
  const auto select = omni::fn::constant(omni::fn::constant(policy));
  const auto write = omni::cbor::serialize.tdm_select_policy(select);
  const auto read = omni::cbor::deserialize.tdm_select_policy(select);
  const omni::type_t<reading> type{};
  const std::vector<std::uint8_t> bytes{0xa1, 0x61, 'v', 3};

  EXPECT_EQ(bytes, write(reading{3}));
  EXPECT_EQ(std::vector<std::uint8_t>{0xa0}, write(reading{}));

  const auto supplied = read(type, bytes);
  const auto null = read(type, "\xa1\x63old\xf6");
  const auto missing =
    read(type, "\xa1\x65value\x02", omni::cbor::unknown_policy::allow);

  EXPECT_TRUE(supplied);
  EXPECT_TRUE(null);
  EXPECT_TRUE(missing);
  if (supplied)
    EXPECT_EQ(3, supplied->value);
  if (null)
    EXPECT_FALSE(null->value);
  if (missing)
    EXPECT_EQ(9, missing->value);
}

struct fixed_flags {
  const int version = 3;
  static const int cache = 99;
  unsigned mode : 3;
};

TEST(cbor_mapping, retains_fixed_defaults_and_checks_bit_field_ranges) {
  const auto schema =
    omni::cbor::deserialize.render_cddl(omni::type_t<fixed_flags>{});

  ASSERT_TRUE(schema);
  EXPECT_NE(std::string::npos, schema->find(R"("version": any)"));
  EXPECT_NE(std::string::npos, schema->find(R"("mode": 0..7)"));

  const auto value = omni::cbor::deserialize(omni::type_t<fixed_flags>{},
    omni::compat::string_view{"\xa2\x67version\x09\x64mode\x07", 16});

  EXPECT_TRUE(value);
  if (value) {
    EXPECT_EQ(3, value->version);
    EXPECT_EQ(7u, value->mode);

    const omni::compat::string_view expected{"\xa2\x67version\x03\x64mode\x07",
      16};
    EXPECT_EQ(std::vector<std::uint8_t>(expected.begin(), expected.end()),
      omni::cbor::serialize(*value));
  }

  const auto overflow = omni::cbor::deserialize(omni::type_t<fixed_flags>{},
    omni::compat::string_view{"\xa1\x64mode\x08", 7});

  EXPECT_FALSE(overflow);
  if (!overflow) {
    EXPECT_EQ("mode: value 8 is truncated to 0", overflow.error());
  }
}

const auto invalid_aliases =
  omni::fn::constant(std::make_tuple(std::make_pair(OMNI_META_STRING("missing"),
    std::make_tuple(OMNI_META_STRING("legacy")))));

struct invalid_selector {
  template <typename T>
  auto operator()(omni::type_t<T>) const
    -> decltype(omni::mapping::record_policy.tdm_aliases_by_name(
      invalid_aliases)) {
    return omni::mapping::record_policy.tdm_aliases_by_name(invalid_aliases);
  }
};

TEST(cbor_policy, reports_invalid_policy_names_in_both_operations) {
  const auto write = omni::cbor::serialize.tdm_select_policy(
    omni::fn::default_value<invalid_selector>{});
  const auto read = omni::cbor::deserialize.tdm_select_policy(
    omni::fn::default_value<invalid_selector>{});
  const auto bytes = write(pair_record{});

  EXPECT_FALSE(read.render_cddl(omni::type_t<pair_record>{}));
  EXPECT_FALSE(write.render_cddl(omni::type_t<pair_record>{}));

  EXPECT_FALSE(bytes);
  if (!bytes) {
    EXPECT_EQ("invalid record policy names", bytes.error());
  }

  const auto value =
    read(omni::type_t<pair_record>{}, omni::compat::string_view{"\xa0", 1});

  EXPECT_FALSE(value);
  if (!value) {
    EXPECT_EQ("invalid record policy names", value.error());
  }
}

} // namespace
