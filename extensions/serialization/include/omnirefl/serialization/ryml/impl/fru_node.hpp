#pragma once

/** Functional updates of built-in node-check toggles. */

#include <omnirefl/compat.hpp>
#include <omnirefl/functional.hpp>

#include <type_traits>
#include <utility>

namespace omni {
namespace ryml {

template <typename WithNodeCheck>
struct map_string_node_t;

template <typename WithNodeCheck>
struct map_boolean_node_t;

template <typename WithNodeCheck>
struct map_integer_node_t;

template <typename WithNodeCheck>
struct map_number_node_t;

template <typename WithNodeCheck>
struct map_arithmetic_node_t;

template <typename WithNodeCheck>
struct map_range_node_t;

template <typename WithNodeCheck>
struct map_value_node_t;

namespace detail {

template <typename WithNodeCheck>
struct fru_for_map_string_node {
  private:
  using owner_t = map_string_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_string_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_string_node_t<compat::decay_t<Value>> {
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
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename WithNodeCheck>
struct fru_for_map_boolean_node {
  private:
  using owner_t = map_boolean_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_boolean_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_boolean_node_t<compat::decay_t<Value>> {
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
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename WithNodeCheck>
struct fru_for_map_integer_node {
  private:
  using owner_t = map_integer_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_integer_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_integer_node_t<compat::decay_t<Value>> {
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
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename WithNodeCheck>
struct fru_for_map_number_node {
  private:
  using owner_t = map_number_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_number_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_number_node_t<compat::decay_t<Value>> {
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
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename WithNodeCheck>
struct fru_for_map_arithmetic_node {
  private:
  using owner_t = map_arithmetic_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_arithmetic_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_arithmetic_node_t<compat::decay_t<Value>> {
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
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename WithNodeCheck>
struct fru_for_map_range_node {
  private:
  using owner_t = map_range_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_range_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_range_node_t<compat::decay_t<Value>> {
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
  constexpr const owner_t &derived() const & {
    return static_cast<const owner_t &>(*this);
  }

  OMNI_CPP14_CONSTEXPR owner_t &derived() & {
    return static_cast<owner_t &>(*this);
  }
};

template <typename WithNodeCheck>
struct fru_for_map_value_node {
  private:
  using owner_t = map_value_node_t<WithNodeCheck>;

  public:
  /** (QoL) Functional update of .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  constexpr auto fru_with_node_check(
    Value &&value) const & -> map_value_node_t<compat::decay_t<Value>> {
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
      compat::invoke_result_t<F, const WithNodeCheck &, const owner_t &>>>
  constexpr auto fru_with_node_check(omni::fn::over_t<F> update)
    const & -> decltype(this->fru_with_node_check(std::declval<Result>())) {
    return this->fru_with_node_check(Result(compat::invoke(
      std::move(update.function),
      this->derived().with_node_check,
      this->derived())));
  }

  /** (QoL) Functional update consuming .with_node_check. */
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (!omni::traits::is_specialization_of<omni::fn::over_t, Value>()
      && std::is_constructible<compat::decay_t<Value>, Value &&>::value))
  OMNI_CPP14_CONSTEXPR auto fru_with_node_check(
    Value &&value) && -> map_value_node_t<compat::decay_t<Value>> {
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
