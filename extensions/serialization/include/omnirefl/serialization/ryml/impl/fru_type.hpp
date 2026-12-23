#pragma once

/** Functional updates for range mappings. */

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace ryml {

template <typename Policy>
struct map_range_t;

namespace detail {

template <typename Policy>
struct fru_for_map_range {
  private:
  using owner_t = map_range_t<Policy>;

  public:
  /** (QoL) Functional update of the shared mapping policy. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_policy(
    Value &&value) const & -> map_range_t<compat::decay_t<Value>> {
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
    Value &&value) && -> map_range_t<compat::decay_t<Value>> {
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
} // namespace ryml
} // namespace omni
