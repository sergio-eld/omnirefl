#pragma once

/** Value-preserving expectations, independent of reflection and documents.
 * Bound objects expose `.bound`; compositions expose `.checks` (or `.check`
 * for negation), so consumers can inspect constraints without executing them.
 * Include this header for `omni::fn::expect` in C++11 and later. */

#include <omnirefl/extensions/impl/expect.hpp>

namespace omni {
namespace fn {
namespace expect {

/** Failed value constraint; consuming extensions supply the source location. */
enum class error { min, max, gt, lt, negated };

/** Inclusive lower bound. */
template <typename Bound>
struct min_t final {
  using expectation_tag = void;

  Bound bound;

  template <typename T>
  auto operator()(T value) const -> decltype(detail::compare(value, bound),
    compat::expected<T, error>{std::move(value)}) {
    const auto order = detail::compare(value, bound);
    if (order == detail::ordering::greater || order == detail::ordering::equal)
      return std::move(value);
    return compat::unexpected<error>{error::min};
  }
};

/** Inclusive upper bound. */
template <typename Bound>
struct max_t final {
  using expectation_tag = void;

  Bound bound;

  template <typename T>
  auto operator()(T value) const -> decltype(detail::compare(value, bound),
    compat::expected<T, error>{std::move(value)}) {
    const auto order = detail::compare(value, bound);
    if (order == detail::ordering::less || order == detail::ordering::equal)
      return std::move(value);
    return compat::unexpected<error>{error::max};
  }
};

/** Exclusive lower bound. */
template <typename Bound>
struct gt_t final {
  using expectation_tag = void;

  Bound bound;

  template <typename T>
  auto operator()(T value) const -> decltype(detail::compare(value, bound),
    compat::expected<T, error>{std::move(value)}) {
    if (detail::compare(value, bound) == detail::ordering::greater)
      return std::move(value);
    return compat::unexpected<error>{error::gt};
  }
};

/** Exclusive upper bound. */
template <typename Bound>
struct lt_t final {
  using expectation_tag = void;

  Bound bound;

  template <typename T>
  auto operator()(T value) const -> decltype(detail::compare(value, bound),
    compat::expected<T, error>{std::move(value)}) {
    if (detail::compare(value, bound) == detail::ordering::less)
      return std::move(value);
    return compat::unexpected<error>{error::lt};
  }
};

/** Left-to-right monadic conjunction; a failure skips remaining checks.
 * Checks return the same result type and compose through `.and_then`,
 * preserving transformed values and accumulated diagnostics. */
template <typename... Check>
struct all_t final {
  using expectation_tag = void;

  std::tuple<Check...> checks;

  template <typename T>
  auto operator()(T value) const
    -> decltype(std::declval<typename detail::result_for<
        T, std::tuple<Check...>>::type>().and_then(std::get<0>(checks))) {
    return detail::all_steps<1, sizeof...(Check)>::call(checks,
      compat::invoke(std::get<0>(checks), std::move(value)));
  }

  static_assert(sizeof...(Check) > 0, "all requires at least one validator");
};

/** First successful validation wins; if all fail, returns the last failure.
 * Failed alternatives' diagnostics are discarded. Each attempt receives the
 * original value, requiring a copyable T and compatible result types. */
template <typename... Check>
struct any_t final {
  using expectation_tag = void;

  std::tuple<Check...> checks;

  template <typename T>
  auto operator()(T value) const
    -> typename detail::result_for<T, std::tuple<Check...>>::type {
    static_assert(std::is_copy_constructible<T>::value,
      "alternative validation requires a copyable value");
    return detail::any_steps<0, sizeof...(Check) - 1>::call(
      checks, std::move(value));
  }

  static_assert(sizeof...(Check) > 0, "any requires at least one validator");
};

/** Accepts the original value when the inner validator fails.
 * Discards the inner result and diagnostics; requires a copyable T. */
template <typename Check>
struct not_t final {
  using expectation_tag = void;

  Check check;

  template <typename T>
  auto operator()(T value) const -> decltype(
    detail::succeeded(compat::invoke(check, T(value)), 0),
    std::declval<typename detail::result_for<T, std::tuple<Check>>::type>(),
    compat::expected<T, error>{std::move(value)}) {
    static_assert(std::is_copy_constructible<T>::value,
      "negated validation requires a copyable value");
    if (!detail::succeeded(compat::invoke(check, T(value)), 0))
      return std::move(value);
    return compat::unexpected<error>{error::negated};
  }
};

/** Compose callbacks, including those without expectation operators. */
template <typename First, typename... Rest>
constexpr auto all(First first, Rest... rest)
  -> decltype(detail::compose<all_t>(std::tuple_cat(
    detail::parts<all_t>(std::move(first)),
    detail::parts<all_t>(std::move(rest))...))) {
  return detail::compose<all_t>(std::tuple_cat(
    detail::parts<all_t>(std::move(first)),
    detail::parts<all_t>(std::move(rest))...));
}

template <typename First, typename... Rest>
constexpr auto any(First first, Rest... rest)
  -> decltype(detail::compose<any_t>(std::tuple_cat(
    detail::parts<any_t>(std::move(first)),
    detail::parts<any_t>(std::move(rest))...))) {
  return detail::compose<any_t>(std::tuple_cat(
    detail::parts<any_t>(std::move(first)),
    detail::parts<any_t>(std::move(rest))...));
}

/** Flatten adjacent conjunctions, preserving grouping and operand order. */
OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (detail::is_check<Left>::value || detail::is_check<Right>::value))
constexpr auto operator&&(Left left, Right right)
  -> decltype(expect::all(std::move(left), std::move(right))) {
  return expect::all(std::move(left), std::move(right));
}

OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (detail::is_check<Left>::value || detail::is_check<Right>::value))
constexpr auto operator||(Left left, Right right)
  -> decltype(expect::any(std::move(left), std::move(right))) {
  return expect::any(std::move(left), std::move(right));
}

OMNI_CONSTRAINED_TEMPLATE((typename Check), (detail::is_check<Check>::value))
constexpr not_t<Check> operator!(Check check) { return {std::move(check)}; }

// Parentheses protect declarations from Windows min/max macros.
template <typename Bound>
constexpr min_t<Bound> (min)(Bound bound) { return {std::move(bound)}; }

template <typename Bound>
constexpr max_t<Bound> (max)(Bound bound) { return {std::move(bound)}; }

template <typename Bound>
constexpr gt_t<Bound> gt(Bound bound) { return {std::move(bound)}; }

template <typename Bound>
constexpr lt_t<Bound> lt(Bound bound) { return {std::move(bound)}; }

constexpr min_t<int> non_negative{0};

/** Inclusive interval, represented as an inspectable min/max conjunction. */
template <typename Lower, typename Upper>
constexpr auto in_range(Lower lower, Upper upper)
  -> decltype((min)(std::move(lower)) && (max)(std::move(upper))) {
  return (min)(std::move(lower)) && (max)(std::move(upper));
}

} // namespace expect
} // namespace fn
} // namespace omni
