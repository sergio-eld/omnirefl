#include "json_match.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {

// Default lookup selects the variant mapper; each alternative keeps its own
// scalar representation, including the distinction between 42 and "42".
TEST(variant_mapping, scalar_alternatives) {
  const auto boolean = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<bool, int, std::string>>{}, "true");
  EXPECT_TRUE(boolean.value) << boolean.diagnostics;
  if (boolean.value)
    EXPECT_TRUE(omni::compat::holds_alternative<bool>(*boolean.value));

  const auto number = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<bool, int, std::string>>{}, "42");
  EXPECT_TRUE(number.value) << number.diagnostics;
  if (number.value) {
    const auto value = omni::compat::get_if<int>(&*number.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ(42, *value);
    EXPECT_EQ("42", omni::ryml::as_json(*number.value));
  }

  const auto text = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<bool, int, std::string>>{}, R"("42")");
  EXPECT_TRUE(text.value) << text.diagnostics;
  if (text.value) {
    const auto value = omni::compat::get_if<std::string>(&*text.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ("42", *value);
    EXPECT_EQ(R"("42")", omni::ryml::as_json(*text.value));
  }
}

TEST(variant_mapping, preserves_integral_valued_double) {
  using number = omni::compat::variant<double, int>;
  const auto json = omni::ryml::as_json(number{0.0});
  EXPECT_EQ("0.0", json);

  const auto result = omni::ryml::deserialize(omni::type_t<number>{}, json);
  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_TRUE(omni::compat::holds_alternative<double>(*result.value));
}

struct measurements {
  double missing;
  omni::compat::variant<std::string, double> upper;
  omni::compat::variant<double, std::string> lower;
  std::string label;
};

TEST(variant_mapping, nonfinite_numbers_round_trip) {
  const auto infinity = std::numeric_limits<double>::infinity();
  const measurements values{std::numeric_limits<double>::quiet_NaN(),
    infinity,
    -infinity,
    ".inf"};

  EXPECT_EQ(R"(".nan")", omni::ryml::as_json(-values.missing));

  for (const auto &document :
    {omni::ryml::as_json(values), omni::ryml::as_yaml(values)}) {
    SCOPED_TRACE(document);
    const auto result =
      omni::ryml::deserialize(omni::type_t<measurements>{}, document);
    EXPECT_TRUE(result.value) << result.diagnostics;
    if (result.value) {
      EXPECT_TRUE(std::isnan(result.value->missing));
      EXPECT_EQ(values.upper, result.value->upper);
      EXPECT_EQ(values.lower, result.value->lower);
      EXPECT_EQ(values.label, result.value->label);
    }
  }
}

TEST(variant_mapping, quoted_decimal_stays_text) {
  using value = omni::compat::variant<double, std::string>;
  const auto result =
    omni::ryml::deserialize(omni::type_t<std::vector<value>>{}, R"([42,"42"])");
  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value)
    EXPECT_EQ((std::vector<value>{42.0, std::string{"42"}}), *result.value);
  EXPECT_FALSE(
    omni::ryml::deserialize(omni::type_t<double>{}, R"("42")").value);
}

enum class status { idle, busy };

// A fitting integer wins over the broader number mapper regardless of order.
TEST(variant_mapping, numeric_specificity) {
  const auto integer = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<double, int>>{}, "42");
  EXPECT_TRUE(integer.value) << integer.diagnostics;
  if (integer.value) {
    const auto value = omni::compat::get_if<int>(&*integer.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ(42, *value);
  }

  const auto real = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<double, int>>{}, "42.5");
  EXPECT_TRUE(real.value) << real.diagnostics;
  if (real.value) {
    const auto value = omni::compat::get_if<double>(&*real.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ(42.5, *value);
  }

  const auto input = std::to_string((std::numeric_limits<int>::max)()) + "0";
  const auto wide = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<double, int>>{}, input);
  EXPECT_TRUE(wide.value) << wide.diagnostics;
  if (wide.value) {
    const auto value = omni::compat::get_if<double>(&*wide.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ(std::stod(input), *value);
  }
}

// The recognized enum name wins even when string is declared first.
TEST(variant_mapping, enum_name_is_more_specific_than_string) {
  const auto result = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<std::string, status>>{}, R"("busy")");
  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value) {
    EXPECT_TRUE(omni::compat::holds_alternative<status>(*result.value));
    EXPECT_EQ(R"("busy")", omni::ryml::as_json(*result.value));
  }

  const auto text = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<std::string, status>>{}, R"("donkey")");
  EXPECT_TRUE(text.value) << text.diagnostics;
  EXPECT_TRUE(text.diagnostics.empty());
  if (text.value) {
    const auto value = omni::compat::get_if<std::string>(&*text.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ("donkey", *value);
  }
}

struct point { int x; };

TEST(variant_mapping, record_and_sequence_shapes) {
  const auto record = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<point, std::vector<int>>>{},
    R"({"x":7})");
  EXPECT_TRUE(record.value) << record.diagnostics;
  if (record.value) {
    const auto value = omni::compat::get_if<point>(&*record.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ(7, value->x);
    EXPECT_TRUE(serialization_test::matches_json(R"({"x":7})",
      omni::ryml::as_json(*record.value)));
  }

  const auto sequence = omni::ryml::deserialize(
    omni::type_t<omni::compat::variant<point, std::vector<int>>>{}, "[3,7]");
  EXPECT_TRUE(sequence.value) << sequence.diagnostics;
  if (sequence.value) {
    const auto value = omni::compat::get_if<std::vector<int>>(&*sequence.value);
    EXPECT_NE(nullptr, value);
    if (value)
      EXPECT_EQ((std::vector<int>{3, 7}), *value);
  }
}

struct choice { omni::compat::variant<bool, int> value; };

TEST(variant_mapping, reports_unmatched_shape_at_the_field) {
  const auto result = omni::ryml::deserialize(
    omni::type_t<choice>{}, R"({"value":[]})");
  EXPECT_FALSE(result.value);
  EXPECT_EQ("/value: value does not match any allowed alternative",
    result.diagnostics);
}

// Deferred: two records, two sequences, or opaque custom mappings need an
// agreed discriminator policy rather than an accidental declaration-order win.
//   deserialize(type<compat::variant<first_record, second_record>>, document);
// TODO: [medium] Null alternatives await explicit nullptr_t/monostate mappings.

} // namespace
