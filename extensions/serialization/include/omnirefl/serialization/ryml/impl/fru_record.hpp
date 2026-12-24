#pragma once

/** Functional record update providers; owners remain aggregates from
 * C++17 onward. Definitions precede the public default objects. */

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace ryml {
namespace reflected_scope {

template <typename Policy, typename WithNodeCheck>
struct map_object_node_t;

template <typename Policy>
struct map_record_t;

namespace detail {

template <typename Policy, typename WithNodeCheck>
struct fru_for_map_object_node {
  private:
  using owner_t = map_object_node_t<Policy, WithNodeCheck>;

  public:
  /** (QoL) Functional update of the shared mapping policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_copy_constructible<WithNodeCheck>::value))
  constexpr auto fru_policy(Value &&value)
    const & -> map_object_node_t<compat::decay_t<Value>, WithNodeCheck> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
      /*depth_base=*/{},
#endif
      std::forward<Value>(value),
      this->derived().with_node_check,
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const Policy &, const owner_t &>>>
  constexpr auto fru_policy(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_policy(std::declval<Result>())) {
    return this->fru_policy(Result(compat::invoke(std::move(update.function),
      this->derived().policy,
      this->derived())));
  }

  /** (QoL) Functional update consuming the bound policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_move_constructible<WithNodeCheck>::value))
  OMNI_CPP14_CONSTEXPR auto fru_policy(Value &&value)
    && -> map_object_node_t<compat::decay_t<Value>, WithNodeCheck> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
      /*depth_base=*/{},
#endif
      std::forward<Value>(value),
      std::move(this->derived().with_node_check),
    };
  }

  template <typename F,
    typename Result =
      compat::decay_t<compat::invoke_result_t<F, Policy &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_policy(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_policy(std::declval<Result>())) {
    return std::move(*this).fru_policy(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().policy),
      static_cast<const owner_t &>(*this))));
  }

  /** (QoL) Functional update of .with_node_check, copying the policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_copy_constructible<Policy>::value))
  constexpr auto fru_with_node_check(Value &&value)
    const & -> map_object_node_t<Policy, compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
      /*depth_base=*/{},
#endif
      this->derived().policy,
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update of .with_node_check, moving the policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value
      && std::is_move_constructible<Policy>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_object_node_t<Policy, compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
      /*depth_base=*/{},
#endif
      std::move(this->derived().policy),
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, WithNodeCheck &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    omni::fn::over_t<F> update) && -> decltype(std::move(*this)
      .fru_with_node_check(std::declval<Result>())) {
    return std::move(*this).fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().with_node_check),
      static_cast<const owner_t &>(*this))));
  }

  private:
  // Direct returns keep the updater bodies constexpr-compatible with C++11.
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename Policy>
struct fru_for_map_record {
  private:
  using owner_t = map_record_t<Policy>;

  public:
  /** (QoL) Functional update of the shared mapping policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_policy(
    Value &&value) const & -> map_record_t<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
      /*depth_base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result = compat::decay_t<
      compat::invoke_result_t<F, const Policy &, const owner_t &>>>
  constexpr auto fru_policy(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_policy(std::declval<Result>())) {
    return this->fru_policy(Result(compat::invoke(std::move(update.function),
      this->derived().policy,
      this->derived())));
  }

  /** (QoL) Functional update consuming the bound policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_policy(
    Value &&value) && -> map_record_t<compat::decay_t<Value>> {
    return {
#if defined(__cpp_aggregate_bases) && 201603L <= __cpp_aggregate_bases
      /*fru_base=*/{},
      /*depth_base=*/{},
#endif
      std::forward<Value>(value),
    };
  }

  template <typename F,
    typename Result =
      compat::decay_t<compat::invoke_result_t<F, Policy &&, const owner_t &>>>
  OMNI_CPP14_CONSTEXPR auto fru_policy(omni::fn::over_t<F> update)
    && -> decltype(std::move(*this).fru_policy(std::declval<Result>())) {
    return std::move(*this).fru_policy(Result(compat::invoke(
      std::move(update.function),
      std::move(this->derived().policy),
      static_cast<const owner_t &>(*this))));
  }

  private:
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

} // namespace detail
} // namespace reflected_scope
} // namespace ryml
} // namespace omni
