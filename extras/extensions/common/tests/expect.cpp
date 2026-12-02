/** Shared validators: bounds, inspectable composition, value propagation. */
#include <omnirefl/extensions/expect.hpp>

#include <gtest/gtest.h>

#include <limits>
#include <tuple>

namespace {

namespace expect = omni::fn::expect;
using result_t = omni::compat::expected<int, expect::error>;

// Ordinary Boolean predicates are not value-preserving validators.
struct positive_predicate {
  bool operator()(int value) const { return value > 0; }
};

static_assert(!omni::compat::is_invocable<decltype(
    expect::all(positive_predicate{}, positive_predicate{})), int>::value,
  "Conjunction must reject Boolean predicates");
static_assert(!omni::compat::is_invocable<decltype(
    expect::any(positive_predicate{}, positive_predicate{})), int>::value,
  "Disjunction must reject Boolean predicates");

TEST(expectations, inclusive_bounds) {
  const auto validate = expect::non_negative && expect::max(100)
    && expect::min(4U);

  // Schema consumers can inspect flat conjunctions and their configured bounds.
  static_assert(std::tuple_size<decltype(validate.checks)>::value == 3,
    "Conjunctions expose each constituent check");
  EXPECT_EQ(100, std::get<1>(validate.checks).bound);
  EXPECT_EQ(result_t{4}, validate(4));
  EXPECT_EQ(result_t{100}, validate(100));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::min}), validate(-1));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::max}), validate(101));

  // A negative integer must not pass an unsigned bound after conversion.
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::min}),
    expect::min(std::numeric_limits<unsigned>::max())(-1));
}

TEST(expectations, exclusive_bounds_and_negation) {
  const auto validate = expect::gt(0) && expect::lt(10);

  EXPECT_EQ(result_t{1}, validate(1));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::gt}), validate(0));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::lt}), validate(10));
  EXPECT_EQ(result_t{10}, (!validate)(10));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::negated}), (!validate)(1));
}

TEST(expectations, alternatives_preserve_grouping_and_original_value) {
  const auto increment = [](int value)
    -> omni::compat::expected<int, expect::error> { return value + 1; };
  const auto validate = expect::all(increment, expect::in_range(0, 10))
    || (expect::min(100) && expect::max(200)) || expect::lt(0);

  static_assert(std::tuple_size<decltype(validate.checks)>::value == 3,
    "Disjunctions flatten alternatives while preserving each conjunction");
  EXPECT_EQ(result_t{10}, validate(9));
  EXPECT_EQ(result_t{100}, validate(100));
  EXPECT_EQ(result_t{-2}, validate(-2));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::lt}), validate(50));
}

TEST(expectations, floating_bounds_reject_nan) {
  const auto validate = expect::in_range(0.0, 1.0);

  EXPECT_EQ((omni::compat::expected<double, expect::error>{0.5}),
    validate(0.5));
  EXPECT_EQ((omni::compat::unexpected<expect::error>{
    expect::error::min}),
    validate(std::numeric_limits<double>::quiet_NaN()));
}

} // namespace
