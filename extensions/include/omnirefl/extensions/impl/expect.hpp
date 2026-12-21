#pragma once

#include <omnirefl/extensions/compat.hpp>

#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace fn {
namespace expect {
namespace detail {

template <typename Left, typename Right>
struct mixed_sign_integers: compat::conjunction<
    std::is_integral<Left>, std::is_integral<Right>,
    compat::bool_constant<
      std::is_signed<Left>::value != std::is_signed<Right>::value>> {};

OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (!mixed_sign_integers<Left, Right>::value))
constexpr auto less(const Left &left, const Right &right)
  -> decltype(left < right) { return left < right; }

// Exclude negative operands before the usual integer conversion. Once both
// are nonnegative, their common type preserves both values. Unary + applies
// integer promotions, avoiding bool-comparison warnings in the sign tests.
OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (mixed_sign_integers<Left, Right>::value))
constexpr bool less(const Left &left, const Right &right) {
  using common_type = typename std::common_type<Left, Right>::type;
  return +left < 0 || (+right >= 0
    && static_cast<common_type>(left) < static_cast<common_type>(right));
}

OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (!mixed_sign_integers<Left, Right>::value))
constexpr auto less_equal(const Left &left, const Right &right)
  -> decltype(left <= right) { return left <= right; }

OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (mixed_sign_integers<Left, Right>::value))
constexpr bool less_equal(const Left &left, const Right &right) {
  using common_type = typename std::common_type<Left, Right>::type;
  return +left < 0 || (+right >= 0
    && static_cast<common_type>(left) <= static_cast<common_type>(right));
}

// Probe every child so policy validation rejects an incompatible later check
// without instantiating the composition's execution body.
template <typename T, typename Checks, typename = void>
struct result_for {};

template <typename T, typename First, typename... Rest>
struct result_for<T, std::tuple<First, Rest...>, compat::void_t<
    typename compat::invoke_result_t<const First &, T &&>::value_type,
    compat::invoke_result_t<const Rest &, T &&>...>>:
    std::enable_if<compat::conjunction<
      std::is_same<T, typename compat::invoke_result_t<
        const First &, T &&>::value_type>,
      std::is_same<compat::invoke_result_t<const First &, T &&>,
        compat::invoke_result_t<const Rest &, T &&>>...>::value,
      compat::invoke_result_t<const First &, T &&>> {};

template <std::size_t Index, std::size_t Size>
struct all_steps {
  template <typename Checks, typename Result>
  static Result call(const Checks &checks, Result result) {
    return all_steps<Index + 1, Size>::call(checks,
      std::move(result).and_then(std::get<Index>(checks)));
  }
};

template <std::size_t Size>
struct all_steps<Size, Size> {
  template <typename Checks, typename Result>
  static Result call(const Checks &, Result result) { return result; }
};

// Diagnostic-bearing results expose an optional `.value` instead of bool.
template <typename Result>
auto succeeded(const Result &result, int) -> decltype(bool(result)) {
  return bool(result);
}

template <typename Result>
auto succeeded(const Result &result, long) -> decltype(bool(result.value)) {
  return bool(result.value);
}

template <std::size_t Index, std::size_t Size>
struct any_steps {
  template <typename Checks, typename T>
  static auto call(const Checks &checks, T &&value)
    -> decltype(compat::invoke(std::get<Index>(checks), T(value))) {
    auto result = compat::invoke(std::get<Index>(checks), T(value));
    return succeeded(result, 0) ? std::move(result)
      : any_steps<Index + 1, Size>::call(checks, std::move(value));
  }
};

template <std::size_t Size>
struct any_steps<Size, Size> {
  template <typename Checks, typename T>
  static auto call(const Checks &checks, T &&value)
    -> decltype(compat::invoke(std::get<Size>(checks), std::move(value))) {
    return compat::invoke(std::get<Size>(checks), std::move(value));
  }
};

template <typename Check, typename = void>
struct is_check: std::false_type {};

template <typename Check>
struct is_check<Check, compat::void_t<typename Check::expectation_tag>>:
    std::true_type {};

// Flatten matching operators' children; preserve mixed grouping.
template <template <typename...> class Composition, typename Check>
constexpr std::tuple<Check> parts(Check check) {
  return {std::move(check)};
}

template <template <typename...> class Composition, typename... Check>
constexpr std::tuple<Check...> parts(Composition<Check...> composition) {
  return std::move(composition.checks);
}

template <template <typename...> class Composition, typename... Check>
constexpr Composition<Check...> compose(std::tuple<Check...> checks) {
  return {std::move(checks)};
}

} // namespace detail
} // namespace expect
} // namespace fn
} // namespace omni
