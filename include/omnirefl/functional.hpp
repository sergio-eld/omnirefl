#pragma once

/** @file
 * Reflection-independent functional utilities.
 * @warning Dependencies on reflected_scope.hpp or generated metadata must not
 * be introduced into this header.
 */

#include <omnirefl/compat.hpp>
#include <omnirefl/traits.hpp>
#include <omnirefl/functional/lookup_table.hpp>

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

// Clang 22 accepts structural class values as non-type template arguments but
// still reports __cpp_nontype_template_args == 201411L.
#if (defined(__cpp_nontype_template_args) \
    && 201911L <= __cpp_nontype_template_args) \
  || (defined(__clang__) && 22 <= __clang_major__ \
    && defined(__cpp_generic_lambdas) && 201707L <= __cpp_generic_lambdas \
    && 202002L <= OMNI_CPLUSPLUS)
#  define OMNI_FN_HAS_NTTP_UNARY 1
#else
#  define OMNI_FN_HAS_NTTP_UNARY 0
#endif

namespace omni {

#if defined(OMNI_TYPE_T_DEFINED)
template <typename T>
struct type_t;
#else
// `type_t` is an instrumentation primitive recognized by the reflection tool.
// todo: consider moving its shared definition to a standalone header.
template <typename T>
struct type_t {
  using type = T;

  template <typename Other>
  constexpr bool operator==(type_t<Other>) const noexcept {
    return std::is_same<T, Other>::value;
  }

  template <typename Other>
  constexpr bool operator!=(type_t<Other>) const noexcept {
    return !std::is_same<T, Other>::value;
  }
};
#  define OMNI_TYPE_T_DEFINED
#endif

namespace fn {

/// Forward a value unchanged, preserving its value category.
struct identity {
  template <typename Value>
  constexpr Value &&operator()(Value &&value) const noexcept {
    return std::forward<Value>(value);
  }
};

/// Ignore the arguments and return a default-constructed Result.
template <typename Result>
struct default_value {
  static_assert(std::is_default_constructible<Result>::value,
    "default_value requires a default-constructible result");

  template <typename... Args>
  constexpr Result operator()(const Args &...) const { return {}; }
};

/** Ignore the arguments and return a copy of the stored value. */
template <typename Value>
struct constant_t {
  Value value;

  template <typename... Args>
  constexpr Value operator()(const Args &...) const { return this->value; }
};

/** Bind a value to a callable that ignores its arguments. */
template <typename Value>
constexpr auto constant(Value &&value)
  -> constant_t<compat::decay_t<Value>> {
  return {std::forward<Value>(value)};
}

/** (Ad hoc: see detail) Boolean validation across instrumentation.
 * @details OMNI_TOOL_RUN selects std::true_type without invoking check;
 * normal compilation evaluates static_cast<bool>(check(args...)). The real
 * check remains defined in both phases.
 * @warning Intended only for isolated static_assert checks through
 * reflected_call. Apply transformations such as not_ before this adapter;
 * do not use its placeholder to select later code or types. */
template <typename Check>
struct instrumented_validation_t {
  Check check;

  // The instrumenter default-constructs the visitor's declared result instead
  // of evaluating it. A bool result would default to false and reject checks.
#if defined(OMNI_TOOL_RUN)
  template <typename... Args>
  constexpr std::true_type operator()(Args &&...args) const {
    return ((void)sizeof...(args), std::true_type{});
  }
#else
  template <typename... Args>
  constexpr auto operator()(Args &&...args) const
    -> decltype(static_cast<bool>(compat::invoke(this->check,
      std::forward<Args>(args)...))) {
    return static_cast<bool>(compat::invoke(this->check,
      std::forward<Args>(args)...));
  }
#endif
};

/** (Ad hoc: see detail) Bind a check for static_assert validation.
 * instrumented_validation :: check -> instrumented_validation_t<check>
 * @details Instrumentation cannot evaluate metadata queries before generation.
 * The adapter supplies a successful placeholder while normal compilation
 * evaluates the real check. See instrumented_validation_t for limitations. */
template <typename Check>
constexpr auto instrumented_validation(Check &&check)
  -> instrumented_validation_t<compat::decay_t<Check>> {
  return {/*check=*/std::forward<Check>(check)};
}

namespace detail {

template <typename WhenTrue, typename WhenFalse>
constexpr auto select(/*condition=*/std::true_type,
  WhenTrue &when_true,
  WhenFalse &,
  int)
  -> decltype(compat::invoke(std::move(when_true))) {
  return compat::invoke(std::move(when_true));
}

template <typename WhenTrue, typename WhenFalse>
constexpr auto select(/*condition=*/std::false_type,
  WhenTrue &,
  WhenFalse &when_false,
  int)
  -> decltype(compat::invoke(std::move(when_false))) {
  return compat::invoke(std::move(when_false));
}

template <typename WhenTrue, typename WhenFalse>
constexpr auto select(bool condition,
  WhenTrue &when_true,
  WhenFalse &when_false,
  int) //
  -> decltype(condition //
      ? compat::invoke(std::move(when_true))
      : compat::invoke(std::move(when_false))) {
  return condition //
    ? compat::invoke(std::move(when_true))
    : compat::invoke(std::move(when_false));
}

#if defined(_MSC_VER) && !defined(__clang__)
// MSVC's legacy ?: rejects different integral_constant results. Unary +
// exposes their numeric values; the int overload wins whenever it is valid,
// preserving references and identical constant types without compiler flags.
template <typename WhenTrue, typename WhenFalse>
constexpr auto select(bool condition,
  WhenTrue &when_true,
  WhenFalse &when_false,
  long) //
  -> decltype(condition //
      ? +compat::invoke(std::move(when_true))
      : +compat::invoke(std::move(when_false))) {
  return condition //
    ? +compat::invoke(std::move(when_true))
    : +compat::invoke(std::move(when_false));
}
#endif

struct integral_constant_base_probe {
  template <typename Value, Value Constant>
  static std::true_type test(const std::integral_constant<Value, Constant> *);

  static std::false_type test(...);
};

template <typename Derived>
struct is_base_of_integral_constant:
    decltype(integral_constant_base_probe::test(
      std::declval<compat::decay_t<Derived> *>())){};

template <typename Predicate>
using compile_time_result =
  compat::bool_constant<static_cast<bool>(compat::invoke(Predicate{}))>;

template <typename Predicate, typename = void>
struct is_compile_time_predicate: std::false_type {};

template <typename Predicate>
struct is_compile_time_predicate<Predicate,
  compat::void_t<compile_time_result<Predicate>>>: std::true_type {};

#if !defined(__cpp_generic_lambdas) || __cpp_generic_lambdas < 201304L \
  || !defined(__cpp_constexpr) || __cpp_constexpr < 201603L \
  || (defined(_MSC_VER) && !defined(__clang__))
// Callable-object emulation shared by eager `ctad` and deferred `as`.
// C++14 generic lambdas cannot be evaluated in constant expressions.
// MSVC also needs it because substitution of the constrained generic lambda
// incorrectly rejects valid template construction.
template <template <typename...> class Template>
struct type_template_constructor_fn {
  template <typename... Values>
  constexpr auto operator()(Values &&...values) const //
    -> typename std::enable_if<
      traits::is_type_template_constructible_from<Template,
        Values &&...>::value,
      traits::type_template_construct_result_t<Template,
        Values &&...>>::type {
#  if defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
    return Template{std::forward<Values>(values)...};
#  else
    return Template<compat::decay_t<Values>...>{
      std::forward<Values>(values)...};
#  endif
  }
};

template <template <typename...> class Template>
constexpr auto type_template_constructor()
  -> type_template_constructor_fn<Template> {
  return {};
}

#  if defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
template <template <typename, std::size_t> class Template>
struct type_size_template_constructor_fn {
  OMNI_CONSTRAINED_TEMPLATE((typename Value),
    (traits::is_type_size_template_constructible_from<Template,
      Value &&>::value))
  constexpr traits::type_size_template_construct_result_t<Template, Value &&>
    operator()(Value &&value) const {
    return Template{std::forward<Value>(value)};
  }
};

template <template <typename, std::size_t> class Template>
constexpr auto type_size_template_constructor()
  -> type_size_template_constructor_fn<Template> {
  return {};
}
#  endif
#elif defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
template <template <typename...> class Template>
constexpr auto type_template_constructor() {
#  if defined(__cpp_concepts) && 201907L <= __cpp_concepts
  return //
    []<typename... Values>(Values &&...values)
    requires traits::type_template_constructible_from<Template, Values &&...>
  { return Template{std::forward<Values>(values)...}; };
#  else
  return //
    [](auto &&...values) //
    -> typename std::enable_if<
      traits::is_type_template_constructible_from<Template,
        decltype(values)...>::value,
      traits::type_template_construct_result_t<Template,
        decltype(values)...>>::type {
      return Template{std::forward<decltype(values)>(values)...};
    };
#  endif
}

template <template <typename, std::size_t> class Template>
constexpr auto type_size_template_constructor() {
#  if defined(__cpp_concepts) && 201907L <= __cpp_concepts
  return //
    []<typename Value>(Value &&value)
    requires traits::type_size_template_constructible_from<Template, Value &&>
  { return Template{std::forward<Value>(value)}; };
#  else
  return //
    [](auto &&value) //
    -> typename std::enable_if<
      traits::is_type_size_template_constructible_from<Template,
        decltype(value)>::value,
      traits::type_size_template_construct_result_t<Template,
        decltype(value)>>::type {
      return Template{std::forward<decltype(value)>(value)};
    };
#  endif
}
#else
template <template <typename...> class Template>
constexpr auto type_template_constructor() {
  return //
    [](auto &&...values) //
    -> typename std::enable_if<
      traits::is_type_template_constructible_from<Template,
        decltype(values)...>::value,
      traits::type_template_construct_result_t<Template,
        decltype(values)...>>::type {
      return Template<compat::decay_t<decltype(values)>...>{
        std::forward<decltype(values)>(values)...};
    };
}

#endif

} // namespace detail

/** Elevates a stateless predicate into a type-level boolean. */
template <typename Predicate>
struct compile_time_predicate_t {
  template <typename Selected = Predicate>
  constexpr detail::compile_time_result<Selected> operator()() const {
    return {};
  }
};

/** Stores a value for a single consuming invocation. */
template <typename Value>
struct consume_t {
  Value value;

  Value operator()() && {
    return std::move(value);
  }
};

/** Stores a constant in its type for compile-time retrieval. */
template <typename Value, Value Constant>
struct ct_const_t {
  /** Read the stored constant as a value. */
  constexpr operator Value() const noexcept {
    return Constant;
  }

  constexpr std::integral_constant<Value, Constant> operator()() const {
    return {};
  }
};

/** Store a value for a single consuming invocation. */
template <typename Value>
consume_t<Value> consume(Value value) {
  return {std::move(value)};
}

#if defined(__cpp_nontype_template_parameter_auto) \
  && 201606L <= __cpp_nontype_template_parameter_auto
/** Return a callable constant for compile-time dispatch. */
template <auto Value>
constexpr ct_const_t<decltype(Value), Value> ct_const() {
  return {};
}
#else
/**
 * Return a callable constant for compile-time dispatch.
 *
 * Before C++17, `ct_const<Value>()` is limited to `int` constants because the
 * value type cannot be deduced as a non-type template parameter.
 */
template <int Value>
constexpr ct_const_t<int, Value> ct_const() {
  return {};
}
#endif

/** Elevate a stateless predicate into a type-level boolean. */
template <typename Predicate>
constexpr compile_time_predicate_t<Predicate> ct_pred(Predicate) {
  static_assert(std::is_empty<Predicate>::value,
    "compile-time predicate must be stateless");
  static_assert(detail::is_compile_time_predicate<Predicate>::value,
    "compile-time predicate must produce a bool-convertible constant");
  return {};
}

/** C++11-compatible conditional invocation compositor. */
struct branch_t {
  /**
   * Immediately invoke a predicate and only its selected operation.
   *
   * A runtime predicate converts both operation results to the conditional
   * expression's common result type. A `true_type`/`false_type`-derived
   * predicate or `ct_pred` selects one operation at compile time, so no common
   * result type is required, the discarded operation need not be invocable,
   * and the selected result type is preserved. This provides C++11-compatible
   * `if constexpr`-style branching between callables.
   */
  OMNI_CONSTRAINED_TEMPLATE(
    (typename Predicate, typename WhenTrue, typename WhenFalse),
    (!detail::is_base_of_integral_constant<Predicate>::value))
  constexpr auto operator()(Predicate predicate,
    WhenTrue when_true,
    WhenFalse when_false) const //
    -> decltype(detail::select(compat::invoke(predicate),
      when_true,
      when_false,
      int{})) {
    // Prefer the normal conditional expression over MSVC's numeric fallback.
    return detail::select(compat::invoke(predicate),
      when_true,
      when_false,
      int{});
  }

  OMNI_CONSTRAINED_TEMPLATE(
    (typename Predicate, typename WhenTrue, typename WhenFalse),
    (detail::is_base_of_integral_constant<Predicate>::value))
  constexpr auto operator()(Predicate,
    WhenTrue when_true,
    WhenFalse when_false) const //
    -> decltype(detail::select(Predicate{}, when_true, when_false, int{})) {
    return detail::select(Predicate{}, when_true, when_false, int{});
  }

};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
/** Immediately invoke a predicate and only its selected operation. */
inline constexpr branch_t branch{};
#else
/** Immediately invoke a predicate and only its selected operation. */
static constexpr const branch_t &branch =
  compat::detail::shared_state<branch_t>::value;
#endif

/** Bind leading arguments to a callable. */
OMNI_CONSTRAINED_TEMPLATE((typename Function, typename... Bound),
  (!std::is_same<compat::decay_t<Function>, branch_t>::value || 2 !=
    sizeof...(Bound)))
constexpr auto partial(Function &&function, Bound &&...bound)
  -> decltype(compat::bind_front(std::forward<Function>(function),
    std::forward<Bound>(bound)...)) {
  return compat::bind_front(std::forward<Function>(function),
    std::forward<Bound>(bound)...);
}

namespace detail {

// when(predicate, left) := partial(branch, predicate, left)
template <typename Predicate, typename WhenTrue>
struct partial_branch {
  Predicate predicate;
  WhenTrue when_true;

  template <typename PredicateValue, typename TrueValue>
  constexpr partial_branch(PredicateValue &&predicate_, TrueValue &&when_true_)
      : predicate{std::forward<PredicateValue>(predicate_)}
      , when_true{std::forward<TrueValue>(when_true_)} {}

  template <typename WhenFalse>
  OMNI_CPP14_CONSTEXPR auto operator()(WhenFalse &&when_false) & //
    noexcept(noexcept(branch(predicate,
      when_true,
      std::forward<WhenFalse>(when_false))))
    -> decltype(branch(predicate,
      when_true,
      std::forward<WhenFalse>(when_false))) {
    return branch(predicate, when_true, std::forward<WhenFalse>(when_false));
  }

  template <typename WhenFalse>
  constexpr auto operator()(WhenFalse &&when_false) const & //
    noexcept(noexcept(branch(predicate,
      when_true,
      std::forward<WhenFalse>(when_false))))
    -> decltype(branch(predicate,
      when_true,
      std::forward<WhenFalse>(when_false))) {
    return branch(predicate, when_true, std::forward<WhenFalse>(when_false));
  }

  template <typename WhenFalse>
  OMNI_CPP14_CONSTEXPR auto operator()(WhenFalse &&when_false) && //
    noexcept(noexcept(branch(std::move(predicate),
      std::move(when_true),
      std::forward<WhenFalse>(when_false))))
    -> decltype(branch(std::move(predicate),
      std::move(when_true),
      std::forward<WhenFalse>(when_false))) {
    return branch(std::move(predicate),
      std::move(when_true),
      std::forward<WhenFalse>(when_false));
  }

  template <typename WhenFalse>
  constexpr auto operator()(WhenFalse &&when_false) const && //
    noexcept(noexcept(branch(std::move(predicate),
      std::move(when_true),
      std::forward<WhenFalse>(when_false))))
    -> decltype(branch(std::move(predicate),
      std::move(when_true),
      std::forward<WhenFalse>(when_false))) {
    return branch(std::move(predicate),
      std::move(when_true),
      std::forward<WhenFalse>(when_false));
  }
};

} // namespace detail

/** Bind a predicate and selected operation to `branch`. */
template <typename Predicate, typename WhenTrue>
constexpr auto partial(branch_t,
  Predicate &&predicate,
  WhenTrue &&when_true) //
  -> typename std::enable_if<
    std::is_constructible<compat::decay_t<Predicate>, Predicate &&>::value
      && std::is_move_constructible<compat::decay_t<Predicate>>::value
      && std::is_constructible<compat::decay_t<WhenTrue>, WhenTrue &&>::value
      && std::is_move_constructible<compat::decay_t<WhenTrue>>::value,
    detail::partial_branch<compat::decay_t<Predicate>,
      compat::decay_t<WhenTrue>>>::type {
  return {std::forward<Predicate>(predicate),
    std::forward<WhenTrue>(when_true)};
}

/** Create a `cond` clause by binding a predicate and its selected operation. */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate, typename WhenTrue),
  (!detail::is_base_of_integral_constant<Predicate>::value))
constexpr auto when(Predicate &&predicate, WhenTrue &&when_true) //
  -> decltype(partial(branch,
    std::forward<Predicate>(predicate),
    std::forward<WhenTrue>(when_true))) {
  return partial(branch,
    std::forward<Predicate>(predicate),
    std::forward<WhenTrue>(when_true));
}

OMNI_CONSTRAINED_TEMPLATE((typename Predicate, typename WhenTrue),
  (detail::is_base_of_integral_constant<Predicate>::value))
constexpr auto when(Predicate, WhenTrue &&when_true) //
  -> decltype(partial(branch,
    Predicate{},
    std::forward<WhenTrue>(when_true))) {
  return partial(branch,
    Predicate{},
    std::forward<WhenTrue>(when_true));
}

namespace detail {

// The deferred tail references arguments kept alive by the active `cond`
// full-expression. This keeps C++11 constant evaluation possible while
// preserving the original value categories. The tail is invoked immediately
// by a partially applied branch and must not escape that expression.
template <typename... Clause>
struct cond_tail;

template <typename Otherwise>
struct cond_tail<Otherwise> {
  Otherwise otherwise;

  constexpr cond_tail(Otherwise otherwise_)
      : otherwise{std::forward<Otherwise>(otherwise_)} {}

  constexpr cond_tail(const cond_tail &other)
      : otherwise{std::forward<Otherwise>(other.otherwise)} {}

  template <typename Selected = Otherwise>
  constexpr auto operator()() const && //
    -> decltype(compat::invoke(std::declval<Selected>())) {
    return compat::invoke(std::forward<Otherwise>(otherwise));
  }
};

template <typename Current, typename Next, typename... Rest>
struct cond_tail<Current, Next, Rest...> {
  Current current;
  cond_tail<Next, Rest...> next;

  constexpr cond_tail(Current current_, Next next_, Rest... rest)
      : current{std::forward<Current>(current_)}
      , next{std::forward<Next>(next_), std::forward<Rest>(rest)...} {}

  constexpr cond_tail(const cond_tail &other)
      : current{std::forward<Current>(other.current)}
      , next{other.next} {}

  template <typename Selected = Current>
  constexpr auto operator()() const && //
    -> decltype(compat::invoke(std::declval<Selected>(),
      std::declval<cond_tail<Next, Rest...>>())) {
    return compat::invoke(std::forward<Current>(current), std::move(next));
  }
};

} // namespace detail

/** Evaluate partially applied branches in order, ending with a fallback. */
struct cond_t {
  template <typename Otherwise>
  constexpr auto operator()(Otherwise &&otherwise) const
    -> decltype(compat::invoke(std::forward<Otherwise>(otherwise))) {
    return compat::invoke(std::forward<Otherwise>(otherwise));
  }

  template <typename Current, typename Next, typename... Rest>
  constexpr auto operator()(Current &&current,
    Next &&next,
    Rest &&...rest) const //
    -> decltype(compat::invoke(std::forward<Current>(current),
      detail::cond_tail<Next &&, Rest &&...>{std::forward<Next>(next),
        std::forward<Rest>(rest)...})) {
    return compat::invoke(std::forward<Current>(current),
      detail::cond_tail<Next &&, Rest &&...>{std::forward<Next>(next),
        std::forward<Rest>(rest)...});
  }

};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
/** Evaluate partially applied branches in order, ending with a fallback. */
inline constexpr cond_t cond{};
#else
/** Evaluate partially applied branches in order, ending with a fallback. */
static constexpr const cond_t &cond =
  compat::detail::shared_state<cond_t>::value;
#endif

/**
 * Construct a type-parameter-only class template from forwarded values: a
 * best-effort generic version of `make_xxx` helpers such as `make_pair`.
 * C++17 and newer use CTAD. Earlier standards use each argument's decayed type
 * as a template argument and cannot reproduce custom deduction guides.
 *
```cpp
const auto position = fn::ctad<std::pair>(
  8,  // x
  15  // y
);

// Equivalent construction:
const std::pair<int, int> equivalent{8, 15};
```
 */
template <template <typename...> class Template, typename... Values>
constexpr auto ctad(Values &&...values) //
  -> decltype(detail::type_template_constructor<Template>()(
    std::forward<Values>(values)...)) {
  return detail::type_template_constructor<Template>()(
    std::forward<Values>(values)...);
}

#if defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
/**
 * Construct a class template whose parameters are one type followed by one
 * `std::size_t` using CTAD.
 */
template <template <typename, std::size_t> class Template, typename Value>
constexpr auto ctad(Value &&value) //
  -> decltype(detail::type_size_template_constructor<Template>()(
    std::forward<Value>(value))) {
  return detail::type_size_template_constructor<Template>()(
    std::forward<Value>(value));
}
#endif

/** Construct the type selected by an Omnirefl type tag. */
OMNI_CONSTRAINED_TEMPLATE(
  (template <typename> class Tag, typename To, typename Value),
  (traits::is<type_t, Tag>() && traits::is_brace_constructible<To, Value
    &&>::value))
constexpr To as(Tag<To>, Value &&value) {
  return To{std::forward<Value>(value)};
}

/** Convert a forwarded value with a local copy or move of `conversion`. */
OMNI_CONSTRAINED_TEMPLATE((typename Conversion, typename Value),
  (compat::is_invocable<Conversion &, Value &&>::value))
constexpr auto as(Conversion conversion, Value &&value)
  -> decltype(compat::invoke(conversion, std::forward<Value>(value))) {
  return compat::invoke(conversion, std::forward<Value>(value));
}

template <typename Predicate>
struct not_closure;

namespace detail {

template <typename Tuple, typename = void>
struct is_tuple_like: std::false_type {};

template <typename Tuple>
struct is_tuple_like<Tuple,
  compat::void_t<decltype(std::tuple_size<Tuple>::value)>>: std::true_type {};

// Invoke the nullary type-based protocol without constructing element values.
// Keep its explicit operator-template syntax out of tuple selection logic.
template <typename... Element, typename F>
constexpr auto invoke_type(F &&f)
  -> decltype(std::forward<F>(f).template operator()<Element...>()) {
  return std::forward<F>(f).template operator()<Element...>();
}

template <typename Predicate>
struct is_type_callable: std::is_empty<Predicate> {};

template <typename Predicate>
struct is_type_callable<not_closure<Predicate>>: is_type_callable<Predicate> {};

// Class templates must be materialized as a type for the common filter index
// selection and lazy-closure machinery.
template <template <typename> class Predicate>
struct unary_trait_predicate {
  template <typename Element>
  constexpr bool operator()() const {
    return Predicate<compat::remove_cvref_t<Element>>::value;
  }
};

#if OMNI_FN_HAS_NTTP_UNARY
// A structural predicate value must be encoded in the adapter type because
// tuple indices are selected from types during compilation.
template <auto Predicate>
struct nttp_unary_predicate {
  template <typename Element>
  constexpr bool operator()() const {
    return invoke_type<Element>(Predicate);
  }
};
#endif

// Ad hoc: inspect the predicate's result type because record bindings need an
// existing record and cannot be constructed for filtering. The dual predicate
// protocols require a lazy nullary fallback: probing both can instantiate
// invalid metadata wrappers inside a value predicate's operator template.
// REFACTORME: [high] Reassess predicate filtering to replace this result-type
// probing and dual-protocol fallback without constructing bound elements.
template <typename Predicate, typename Element, typename = void>
struct filter_constant:
    compat::bool_constant<invoke_type<Element>(Predicate{})> {};

template <typename Predicate, typename Element>
struct filter_constant<Predicate,
  Element,
  compat::void_t<decltype(decltype(std::declval<const Predicate &>()(
    std::declval<Element>()))::value)>>:
    compat::bool_constant<bool(decltype(std::declval<const Predicate &>()(
      std::declval<Element>()))::value)> {};

template <typename Predicate,
  typename Tuple,
  typename Remaining,
  typename Selected = compat::index_sequence<>>
struct filtered_indices;

template <typename Predicate,
  typename Tuple,
  std::size_t Index,
  std::size_t... Remaining,
  std::size_t... Selected>
struct filtered_indices<Predicate,
  Tuple,
  compat::index_sequence<Index, Remaining...>,
  compat::index_sequence<Selected...>>:
    filtered_indices<Predicate,
      Tuple,
      compat::index_sequence<Remaining...>,
      compat::conditional_t<filter_constant<Predicate,
        decltype(compat::detail::tuple_get<Index>(
          std::declval<Tuple>()))>::value,
        compat::index_sequence<Selected..., Index>,
        compat::index_sequence<Selected...>>> {};

template <typename Predicate, typename Tuple, std::size_t... Selected>
struct filtered_indices<Predicate,
  Tuple,
  compat::index_sequence<>,
  compat::index_sequence<Selected...>> {
  static_assert(is_type_callable<Predicate>::value,
    "filter predicates must encode selection in their type");
  static_assert(std::is_default_constructible<Predicate>::value,
    "filter predicates must be default constructible");

  using type = compat::index_sequence<Selected...>;
};

template <typename Tuple, std::size_t... Index>
constexpr auto select_tuple(Tuple &&tuple, compat::index_sequence<Index...>)
  -> std::tuple<compat::decay_t<decltype(compat::detail::tuple_get<Index>(
    std::forward<Tuple>(tuple)))>...> {
  return {compat::detail::tuple_get<Index>(std::forward<Tuple>(tuple))...};
}

template <typename Predicate, typename Tuple>
constexpr auto filter_values(Tuple &&tuple)
  -> decltype(select_tuple(std::forward<Tuple>(tuple),
    typename filtered_indices<Predicate,
      Tuple &&,
      compat::make_index_sequence<
        std::tuple_size<compat::remove_cvref_t<Tuple>>::value>>::type{})) {
  return select_tuple(std::forward<Tuple>(tuple),
    typename filtered_indices<Predicate,
      Tuple &&,
      compat::make_index_sequence<
        std::tuple_size<compat::remove_cvref_t<Tuple>>::value>>::type{});
}

template <std::size_t Index, std::size_t Size>
struct any_of_values {
  template <typename Predicate, typename Tuple>
  static constexpr bool call(Predicate &predicate, Tuple &&tuple) {
    return compat::invoke(predicate,
             compat::detail::tuple_get<Index>(std::forward<Tuple>(tuple)))
      || any_of_values<Index + 1, Size>::call(predicate,
        std::forward<Tuple>(tuple));
  }
};

template <std::size_t Size>
struct any_of_values<Size, Size> {
  template <typename Predicate, typename Tuple>
  static constexpr bool call(Predicate &, Tuple &&) {
    return false;
  }
};

template <typename Key, typename Left, typename Right, typename Remaining>
struct matches_any;

template <typename Key,
  typename Left,
  typename Right,
  std::size_t Index,
  std::size_t... Remaining>
struct matches_any<Key,
  Left,
  Right,
  compat::index_sequence<Index, Remaining...>>:
    compat::bool_constant<invoke_type<Left>(Key{})
          == invoke_type<decltype(compat::detail::tuple_get<Index>(
            std::declval<Right>()))>(Key{})
        || matches_any<Key,
          Left,
          Right,
          compat::index_sequence<Remaining...>>::value> {};

template <typename Key, typename Left, typename Right>
struct matches_any<Key, Left, Right, compat::index_sequence<>>:
    std::false_type {};

template <typename Key,
  typename Left,
  typename Right,
  typename Remaining,
  typename Selected = compat::index_sequence<>>
struct diff_indices;

template <typename Key,
  typename Left,
  typename Right,
  std::size_t Index,
  std::size_t... Remaining,
  std::size_t... Selected>
struct diff_indices<Key,
  Left,
  Right,
  compat::index_sequence<Index, Remaining...>,
  compat::index_sequence<Selected...>>:
    diff_indices<Key,
      Left,
      Right,
      compat::index_sequence<Remaining...>,
      compat::conditional_t< //
        matches_any<Key,
          decltype(compat::detail::tuple_get<Index>(std::declval<Left>())),
          Right,
          compat::make_index_sequence<
            std::tuple_size<compat::remove_cvref_t<Right>>::value>>::value,
        compat::index_sequence<Selected...>,
        compat::index_sequence<Selected..., Index>>> {};

template <typename Key, typename Left, typename Right, std::size_t... Selected>
struct diff_indices<Key,
  Left,
  Right,
  compat::index_sequence<>,
  compat::index_sequence<Selected...>> {
  static_assert(is_type_callable<Key>::value,
    "diff_by keys must encode projection in their type");
  static_assert(std::is_default_constructible<Key>::value,
    "diff_by keys must be default constructible");

  using type = compat::index_sequence<Selected...>;
};

template <typename Key, typename Left, typename Right>
constexpr auto diff_by_values(Left &&left, Right &&)
  -> decltype(select_tuple(std::forward<Left>(left),
    typename diff_indices<Key,
      Left &&,
      Right &&,
      compat::make_index_sequence<
        std::tuple_size<compat::remove_cvref_t<Left>>::value>>::type{})) {
  return select_tuple(std::forward<Left>(left),
    typename diff_indices<Key,
      Left &&,
      Right &&,
      compat::make_index_sequence<
        std::tuple_size<compat::remove_cvref_t<Left>>::value>>::type{});
}

constexpr bool same_field_name(const char *left, const char *right) noexcept {
  return *left == *right
    && ('\0' == *left || same_field_name(left + 1, right + 1));
}

template <typename Field>
struct field_name_key {
  static constexpr const char *str() noexcept {
    return compat::remove_cvref_t<Field>::name();
  }
};

template <typename Left, typename Right>
constexpr bool operator==(field_name_key<Left>, field_name_key<Right>) {
  return same_field_name(field_name_key<Left>::str(),
    field_name_key<Right>::str());
}

// An empty result lets `each` remain constexpr under C++11 while preserving
// its discard-only semantics.
struct discard_result {
  template <typename... Value>
  constexpr discard_result(Value &&...) {}
};

#if !defined(__cpp_constexpr) || __cpp_constexpr < 201603L
// C++11 emulation of the constexpr generic lambda used by `each`. This is
// retained through C++14 because lambdas did not become constexpr until C++17.
template <typename Visit>
struct cpp11_visit_each {
  Visit &visit;

  template <typename... Element>
  constexpr discard_result operator()(Element &&...element) const {
    return discard_result{
      (static_cast<void>(compat::invoke(visit, std::forward<Element>(element))),
        0)...,
    };
  }
};

// C++11 emulation of the constexpr generic lambda used by `map`.
template <typename Visit>
struct cpp11_map_visit {
  Visit &visit;

  template <typename... Element>
  constexpr auto operator()(Element &&...element) const
    -> std::tuple<compat::decay_t<decltype(compat::invoke(visit,
      std::forward<Element>(element)))>...> {
    return std::tuple<compat::decay_t<decltype(compat::invoke(visit,
      std::forward<Element>(element)))>...>{
      compat::invoke(visit, std::forward<Element>(element))...};
  }
};

template <typename Accumulator, typename Visit>
constexpr Accumulator foldl_values(Visit &, Accumulator accumulator) {
  return accumulator;
}

// C++11 constant expressions reject assignment, so the left fold uses
// expression-only recursion.
template <typename Accumulator,
  typename Visit,
  typename Element,
  typename... Rest>
constexpr Accumulator foldl_values(Visit &visit,
  Accumulator accumulator,
  Element &&element,
  Rest &&...rest) {
  return foldl_values<Accumulator>(visit,
    compat::invoke(visit,
      std::move(accumulator),
      std::forward<Element>(element)),
    std::forward<Rest>(rest)...);
}

// C++11 emulation of the constexpr generic lambda used by `foldl`.
template <typename Visit, typename Accumulator>
struct cpp11_foldl_visit {
  Visit &visit;
  Accumulator &accumulator;

  template <typename... Element>
  constexpr Accumulator operator()(Element &&...element) const {
    return foldl_values<Accumulator>(visit,
      std::move(accumulator),
      std::forward<Element>(element)...);
  }
};
#endif

// This probes the fold's rvalue bind contract, not general expected storage.
// A function pointer needs no definition even when Result contains local types.
template <typename Result, typename = void>
struct has_fold_and_then: std::false_type {};

template <typename Result>
struct has_fold_and_then<Result, compat::void_t<decltype(
  std::declval<Result &&>().and_then(std::declval<Result (*)(
    typename Result::value_type &&)>()))>>:
    std::is_same<Result, decltype(std::declval<Result &&>().and_then(
      std::declval<Result (*)(typename Result::value_type &&)>()))> {};

// Index one tuple rather than instantiate a tuple for every suffix.
// Named continuations retain C++11 constexpr support and short-circuiting
// without requiring assignment of the expected-like accumulator.
template <std::size_t Index, std::size_t Size>
struct try_fold_values {
  template <typename Visit, typename Result, typename Tuple>
  struct continuation {
    Visit &visit;
    Tuple &tuple;

    template <typename Value>
    constexpr Result operator()(Value &&value) const {
      return try_fold_values<Index + 1, Size>::call(this->visit,
        compat::invoke(this->visit, std::forward<Value>(value),
          compat::detail::tuple_get<Index>(std::forward<Tuple>(this->tuple))),
        std::forward<Tuple>(this->tuple));
    }
  };

  template <typename Visit, typename Result, typename Tuple>
  static constexpr Result call(Visit &visit, Result state, Tuple &&tuple) {
    return std::move(state).and_then(
      continuation<Visit, Result, Tuple>{visit, tuple});
  }
};

template <std::size_t Size>
struct try_fold_values<Size, Size> {
  template <typename Visit, typename Result, typename Tuple>
  static constexpr Result call(Visit &, Result state, Tuple &&) {
    return state;
  }
};

// Keep apply's single evaluation of tuple getters, including value results.
// One reference tuple replaces the separate tuple formerly built per suffix.
// FIXME: [medium] Wide try_fold inputs still hit old tuple depth limits:
// Clang 6/libstdc++ 7 exceeds template-depth=2048 with 160 index-tag
// references. Replace this tuple with flat reference storage, preserving
// expected-like continuation and value categories.
template <typename Visit, typename Result>
struct cpp11_try_fold_visit {
  Visit &visit;
  Result &initial;

  template <typename... Element>
  constexpr Result operator()(Element &&...element) const {
    return try_fold_values<0, sizeof...(Element)>::call(this->visit,
      std::move(this->initial),
      std::forward_as_tuple(std::forward<Element>(element)...));
  }
};

// A right fold needs a named recursive visitor because a parameter pack cannot
// be expanded in reverse.
template <typename Visit, typename Accumulator>
struct foldr_visit {
  Visit &visit;
  Accumulator &accumulator;

  constexpr Accumulator operator()() const {
    return std::move(accumulator);
  }

  template <typename First, typename... Element>
  constexpr Accumulator operator()(First &&first, Element &&...element) const {
    return compat::invoke(visit,
      std::forward<First>(first),
      (*this)(std::forward<Element>(element)...));
  }
};

} // namespace detail

// TODO: Consider returning the final unary visitor like `std::for_each`.
/**
 * Invoke a local copy or move of `visit` once for each element of a standard
 * tuple-like object.
 *
 * The tuple-like protocol is used. General ranges and containers are outside
 * this utility's contract; `each` avoids implying the broader support commonly
 * associated with `for_each`.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Visit, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr detail::discard_result each(Visit visit, Tuple &&tuple) {
#if defined(__cpp_constexpr) && 201603L <= __cpp_constexpr \
  && defined(__cpp_generic_lambdas)
  return compat::apply(
    [&visit](auto &&...element) constexpr {
      return detail::discard_result{
        (static_cast<void>(
           compat::invoke(visit, std::forward<decltype(element)>(element))),
          0)...,
      };
    },
    std::forward<Tuple>(tuple));
#else
  return compat::apply(detail::cpp11_visit_each<Visit>{visit},
    std::forward<Tuple>(tuple));
#endif
}

/** Concatenate two standard tuple-like objects into an owning tuple. */
OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (detail::is_tuple_like<compat::remove_cvref_t<Left>>::value &&
    detail::is_tuple_like<compat::remove_cvref_t<Right>>::value))
constexpr auto concat(Left &&left, Right &&right)
#if !defined(__cpp_return_type_deduction) \
  || __cpp_return_type_deduction < 201304L
  -> decltype(std::tuple_cat(std::forward<Left>(left),
    std::forward<Right>(right)))
#endif
{
  return std::tuple_cat(std::forward<Left>(left), std::forward<Right>(right));
}

/** Return whether `predicate` accepts any tuple element. */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr bool any_of(Predicate predicate, Tuple &&tuple) {
  return detail::any_of_values<0,
    std::tuple_size<compat::remove_cvref_t<Tuple>>::value>::call(predicate,
    std::forward<Tuple>(tuple));
}

/** Return whether `predicate` rejects every tuple element. */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr bool none_of(Predicate predicate, Tuple &&tuple) {
  return !any_of(std::move(predicate), std::forward<Tuple>(tuple));
}

/** Invoke `predicate` and negate its result. */
template <typename Predicate, typename First, typename... Argument>
constexpr auto not_(Predicate predicate, First &&first, Argument &&...argument)
  -> decltype(!compat::invoke(predicate,
    std::forward<First>(first),
    std::forward<Argument>(argument)...)) {
  return !compat::invoke(predicate,
    std::forward<First>(first),
    std::forward<Argument>(argument)...);
}

/** Callable form of a unary Boolean trait, preserving its constant result.
 * Accepts a value for deduction or a type through operator()<T>().
 * The predicate_tag alias enables Boolean predicate composition. */
template <template <typename> class Trait>
struct predicate_t {
  using predicate_tag = void;

  template <typename T>
  constexpr Trait<compat::remove_cvref_t<T>> operator()(const T &) const {
    return {};
  }

  template <typename T>
  constexpr Trait<compat::remove_cvref_t<T>> operator()() const { return {}; }

};

namespace detail {

template <typename Predicate, typename = void>
struct is_predicate: std::false_type {};

template <typename Predicate>
struct is_predicate<Predicate,
  compat::void_t<typename Predicate::predicate_tag>>:
    std::true_type {};

// A class defers invocation substitution until conjunction/disjunction needs
// its value. An alias here would instantiate both operands eagerly.
template <typename Predicate, typename T>
struct predicate_result:
    decltype(Predicate{}(std::declval<const T &>())) {};

} // namespace detail

/** Compile-time conjunction of stateless predicates.
 * A false left result prevents instantiating the right invocation. */
template <typename Left, typename Right>
struct conjunction_predicate_t {
  using predicate_tag = void;

  // A bool_constant result keeps ADL from instantiating skipped operands
  // retained in a conjunction/disjunction's template arguments.
  template <typename T>
  constexpr compat::bool_constant<compat::conjunction<
    detail::predicate_result<Left, T>,
    detail::predicate_result<Right, T>>::value>
  operator()(const T &) const { return {}; }

  template <typename T>
  constexpr compat::bool_constant<compat::conjunction<
    detail::predicate_result<Left, compat::remove_cvref_t<T>>,
    detail::predicate_result<Right, compat::remove_cvref_t<T>>>::value>
  operator()() const { return {}; }
};

/** Compile-time disjunction of stateless predicates.
 * A true left result prevents instantiating the right invocation. */
template <typename Left, typename Right>
struct disjunction_predicate_t {
  using predicate_tag = void;

  template <typename T>
  constexpr compat::bool_constant<compat::disjunction<
    detail::predicate_result<Left, T>,
    detail::predicate_result<Right, T>>::value>
  operator()(const T &) const { return {}; }

  template <typename T>
  constexpr compat::bool_constant<compat::disjunction<
    detail::predicate_result<Left, compat::remove_cvref_t<T>>,
    detail::predicate_result<Right, compat::remove_cvref_t<T>>>::value>
  operator()() const { return {}; }
};

/** Compile-time negation of a stateless predicate. */
template <typename Predicate>
struct not_predicate_t {
  using predicate_tag = void;

  template <typename T>
  constexpr compat::bool_constant<
    !detail::predicate_result<Predicate, T>::value>
  operator()(const T &) const { return {}; }

  template <typename T>
  constexpr compat::bool_constant<!detail::predicate_result<Predicate,
    compat::remove_cvref_t<T>>::value> operator()() const { return {}; }
};

/** Boolean predicate composition; both operands opt in through predicate_tag.
 * Predicates are empty and default constructible; their result types encode
 * selection. Operand expressions are evaluated when composing, while the
 * resulting predicate short-circuits invocation instantiation. */
OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (compat::conjunction<detail::is_predicate<Left>,
    detail::is_predicate<Right>>::value))
constexpr conjunction_predicate_t<Left, Right> operator&&(Left, Right) {
  static_assert(compat::conjunction<std::is_empty<Left>, std::is_empty<Right>,
      std::is_default_constructible<Left>,
      std::is_default_constructible<Right>>::value,
    "Predicate composition requires stateless, default-constructible operands");
  return {};
}

/** Boolean disjunction with the same operand contract as operator&&. */
OMNI_CONSTRAINED_TEMPLATE((typename Left, typename Right),
  (compat::conjunction<detail::is_predicate<Left>,
    detail::is_predicate<Right>>::value))
constexpr disjunction_predicate_t<Left, Right> operator||(Left, Right) {
  static_assert(compat::conjunction<std::is_empty<Left>, std::is_empty<Right>,
      std::is_default_constructible<Left>,
      std::is_default_constructible<Right>>::value,
    "Predicate composition requires stateless, default-constructible operands");
  return {};
}

/** Negation of a compile-time predicate, preserving its Boolean result type. */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate),
  (detail::is_predicate<Predicate>::value))
constexpr not_predicate_t<Predicate> not_(Predicate) {
  static_assert(compat::conjunction<std::is_empty<Predicate>,
      std::is_default_constructible<Predicate>>::value,
    "Predicate composition requires a stateless, "
    "default-constructible operand");
  return {};
}

/** Negate a stateless predicate, including a composed expression. */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate),
  (detail::is_predicate<Predicate>::value))
constexpr not_predicate_t<Predicate> operator!(Predicate predicate) {
  return not_(predicate);
}

/// Accept every type or value in compile-time predicate composition.
template <typename>
using always_true_t = std::true_type;

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<always_true_t> always_true{};
#else
static constexpr const predicate_t<always_true_t> &always_true =
  compat::detail::shared_state<predicate_t<always_true_t>>::value;
#endif

/// Reject every type or value in compile-time predicate composition.
template <typename>
using always_false_t = std::false_type;

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<always_false_t> always_false{};
#else
static constexpr const predicate_t<always_false_t> &always_false =
  compat::detail::shared_state<predicate_t<always_false_t>>::value;
#endif

/// Whether field or function metadata describes a static member.
template <typename Member>
struct is_static_t:
    compat::bool_constant<compat::remove_cvref_t<Member>::is_static()> {};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<is_static_t> is_static{};
#else
static constexpr const predicate_t<is_static_t> &is_static =
  compat::detail::shared_state<predicate_t<is_static_t>>::value;
#endif

/// Whether field or function metadata describes a non-static member.
template <typename Member>
struct is_non_static_t: compat::negation<is_static_t<Member>> {};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<is_non_static_t> is_non_static{};
#else
static constexpr const predicate_t<is_non_static_t> &is_non_static =
  compat::detail::shared_state<predicate_t<is_non_static_t>>::value;
#endif

/** Whether data-member metadata or a binding exposes associated function
 * metadata. Recognizes fixed function_t tags, rather than arbitrary callable
 * objects or function-pointer fields. */
template <typename Member>
struct has_callable_metadata_t:
    compat::bool_constant<
      compat::remove_cvref_t<Member>::has_callable_metadata()> {};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<has_callable_metadata_t> has_callable_metadata{};
#else
static constexpr const predicate_t<has_callable_metadata_t> &has_callable_metadata =
  compat::detail::shared_state<predicate_t<has_callable_metadata_t>>::value;
#endif

/// Whether a data member has no associated function metadata.
template <typename Member>
struct is_non_functional_t:
    compat::negation<has_callable_metadata_t<Member>> {};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<is_non_functional_t> is_non_functional{};
#else
static constexpr const predicate_t<is_non_functional_t> &is_non_functional =
  compat::detail::shared_state<predicate_t<is_non_functional_t>>::value;
#endif

/** Whether the declared data-member type accepts an assigned value of that
 * type. This checks type assignability, not accessibility of a particular
 * record binding or the bound record's constness. */
template <typename Member>
struct is_assignable_t:
    std::is_assignable<typename compat::remove_cvref_t<Member>::type &,
      typename compat::remove_cvref_t<Member>::type> {};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr predicate_t<is_assignable_t> is_assignable{};
#else
static constexpr const predicate_t<is_assignable_t> &is_assignable =
  compat::detail::shared_state<predicate_t<is_assignable_t>>::value;
#endif

namespace detail {

// Reuse the pattern's compile-time string operations without making core
// depend on the extensions' string-view library. Both OMNI_META_STRING
// spellings use the same string template with different text providers.
template <typename Pattern>
struct field_name_matches;

template <template <typename...> class String, typename... Parts>
struct field_name_matches<String<Parts...>> {
  using pattern = String<Parts...>;

  template <typename Field>
  using name = String<field_name_key<Field>>;

  template <typename Field>
  using equals = compat::bool_constant<name<Field>::equals(pattern{})>;

  template <typename Field>
  using starts_with =
    compat::bool_constant<name<Field>::starts_with(pattern{})>;

  template <typename Field>
  using ends_with = compat::bool_constant<name<Field>::ends_with(pattern{})>;

  template <typename Field>
  using contains = compat::bool_constant<name<Field>::contains(pattern{})>;
};

} // namespace detail

/** Project a field name for `diff_by` or match it in a compile-time filter.
 * Pass a static string token, e.g.
 * `!field_name.starts_with(OMNI_META_STRING("_"))`. Matching uses the C++ name,
 * including when a mapping overrides its spelling. */
// TODO: Constrain Field to reflected field metadata or field bindings.
// TODO: Consider a predicate for assignment through a particular binding;
// is_assignable checks only the declared field type.
struct field_name_t {
  template <typename Field>
  constexpr detail::field_name_key<Field> operator()() const {
    return {};
  }

  template <typename Pattern>
  constexpr auto equals(Pattern) const
    -> predicate_t<detail::field_name_matches<Pattern>::template equals> {
    return {};
  }

  template <typename Pattern>
  constexpr auto starts_with(Pattern) const
    -> predicate_t<detail::field_name_matches<Pattern>::template starts_with> {
    return {};
  }

  template <typename Pattern>
  constexpr auto ends_with(Pattern) const
    -> predicate_t<detail::field_name_matches<Pattern>::template ends_with> {
    return {};
  }

  template <typename Pattern>
  constexpr auto contains(Pattern) const
    -> predicate_t<detail::field_name_matches<Pattern>::template contains> {
    return {};
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr field_name_t field_name{};
#else
static constexpr const field_name_t &field_name =
  compat::detail::shared_state<field_name_t>::value;
#endif

/**
 * Select left tuple elements unmatched by any right tuple element.
 *
 * `Key` follows the type-projection protocol with `operator()<Element>()`.
 * `Element` preserves the access category produced by its forwarded tuple;
 * projected keys must support constexpr equality.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Key, typename Left, typename Right),
  (detail::is_tuple_like<compat::remove_cvref_t<Left>>::value &&
    detail::is_tuple_like<compat::remove_cvref_t<Right>>::value))
constexpr auto diff_by(Key, Left &&left, Right &&right)
  -> decltype(detail::diff_by_values<Key>(std::forward<Left>(left),
    std::forward<Right>(right))) {
  return detail::diff_by_values<Key>(std::forward<Left>(left),
    std::forward<Right>(right));
}

/**
 * Select tuple elements whose access types satisfy `Predicate`.
 *
 * Predicate is empty and default-constructible. Its value call returns a
 * Boolean constant type, such as bool_constant; the selection does not construct
 * or inspect tuple elements. A constexpr operator()<Element>() is also accepted.
 * Element preserves the cv/ref category produced by accessing the forwarded
 * tuple. Selected values retain their order and are
 * forwarded into an owning tuple. Use `filter<Trait>()` for a standard unary
 * type trait, or `filter<Predicate>()` for a C++20 structural predicate value.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr auto filter(Predicate, Tuple &&tuple)
  -> decltype(detail::filter_values<Predicate>(std::forward<Tuple>(tuple))) {
  return detail::filter_values<Predicate>(std::forward<Tuple>(tuple));
}

/** Select tuple elements accepted by a unary type trait. */
OMNI_CONSTRAINED_TEMPLATE((template <typename> class Predicate, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr auto filter(Tuple &&tuple)
  -> decltype(filter(detail::unary_trait_predicate<Predicate>{},
    std::forward<Tuple>(tuple))) {
  return filter(detail::unary_trait_predicate<Predicate>{},
    std::forward<Tuple>(tuple));
}

#if OMNI_FN_HAS_NTTP_UNARY
/** Encode a C++20 structural callable value for type-based selection. */
template <auto Predicate>
constexpr detail::nttp_unary_predicate<Predicate> nttp_unary() {
  return {};
}

/** Select tuple elements accepted by a C++20 structural predicate value. */
OMNI_CONSTRAINED_TEMPLATE((auto Predicate, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr auto filter(Tuple &&tuple) {
  return filter(nttp_unary<Predicate>(), std::forward<Tuple>(tuple));
}
#endif

/**
 * Invoke a local copy or move of `visit` for each tuple element and return
 * the results as a tuple of values.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Visit, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
#if defined(__cpp_constexpr) && 201603L <= __cpp_constexpr \
  && defined(__cpp_generic_lambdas)
constexpr auto map(Visit visit, Tuple &&tuple) {
  return compat::apply(
    [&visit](auto &&...element) constexpr {
      return std::tuple<compat::decay_t<decltype(compat::invoke(visit,
        std::forward<decltype(element)>(element)))>...>{
        compat::invoke(visit, std::forward<decltype(element)>(element))...};
    },
    std::forward<Tuple>(tuple));
}
#else
constexpr auto map(Visit visit, Tuple &&tuple)
  -> decltype(compat::apply(detail::cpp11_map_visit<Visit>{visit},
    std::forward<Tuple>(tuple))) {
  return compat::apply(detail::cpp11_map_visit<Visit>{visit},
    std::forward<Tuple>(tuple));
}
#endif

/**
 * Left-fold a tuple with local copies or moves of a binary visitor and an
 * accumulator.
 *
 * @details The accumulator's deduced value type is the result type. An empty
 * tuple returns it without invoking `visit`. C++17 and newer assign each
 * visitor result to a named accumulator, avoiding template recursion. C++11
 * and C++14 instead use expression-only recursion because their
 * constant-expression rules reject that mutation; each result directly
 * initializes the next accumulator.
 */
OMNI_CONSTRAINED_TEMPLATE(
  (typename Visit, typename Accumulator, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr Accumulator
  foldl(Visit visit, Accumulator accumulator, Tuple &&tuple) {
#if defined(__cpp_constexpr) && 201603L <= __cpp_constexpr \
  && defined(__cpp_generic_lambdas)
  return compat::apply(
    [&visit, &accumulator](auto &&...element) constexpr -> Accumulator {
      const int folded[] = {
        0,
        ((accumulator = compat::invoke(visit,
            std::move(accumulator),
            std::forward<decltype(element)>(element))),
          0)...,
      };
      static_cast<void>(folded);
      return std::move(accumulator);
    },
    std::forward<Tuple>(tuple));
#else
  return compat::apply(
    detail::cpp11_foldl_visit<Visit, Accumulator>{visit, accumulator},
    std::forward<Tuple>(tuple));
#endif
}

/** Left fold with an expected-like accumulator and early failure return.
 * Result satisfies traits::is_expected_like, including rvalue and_then, and
 * has a non-void value_type.
 * visit :: (value&&, element) -> Result.
 * A failed result is returned unchanged, without visiting later elements.
 * Failed initial input invokes no steps; an empty tuple returns initial.
 * Element categories are preserved. Result needs construction, not assignment.
 * No expected implementation is required by this header.
 */
OMNI_CONSTRAINED_TEMPLATE(
  (typename Visit, typename Result, typename Tuple),
  (traits::is_expected_like<Result>::value
    && detail::has_fold_and_then<Result>::value
    && detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr Result try_fold(Visit visit, Result initial, Tuple &&tuple) {
  return compat::apply(
    detail::cpp11_try_fold_visit<Visit, Result>{visit, initial},
    std::forward<Tuple>(tuple));
}

/**
 * Right-fold a tuple with local copies or moves of a binary visitor and an
 * accumulator.
 *
 * @details The accumulator's deduced value type is the result type. An empty
 * tuple returns it without invoking `visit`. Elements are visited
 * right-to-left; each visitor result directly initializes the accumulator
 * used with the preceding element.
 */
OMNI_CONSTRAINED_TEMPLATE(
  (typename Visit, typename Accumulator, typename Tuple),
  (detail::is_tuple_like<compat::remove_cvref_t<Tuple>>::value))
constexpr Accumulator
  foldr(Visit visit, Accumulator accumulator, Tuple &&tuple) {
  return compat::apply(
    detail::foldr_visit<Visit, Accumulator>{visit, accumulator},
    std::forward<Tuple>(tuple));
}

/** Stores a conversion for deferred application. */
template <typename Conversion>
struct as_closure {
  Conversion conversion;

  template <typename Value>
  constexpr auto operator()(Value &&value) const & -> decltype(as(conversion,
    std::forward<Value>(value))) {
    return as(conversion, std::forward<Value>(value));
  }

  template <typename Value>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Value &&value) && -> decltype(as(std::move(conversion),
      std::forward<Value>(value))) {
    return as(std::move(conversion), std::forward<Value>(value));
  }

  template <typename Value>
  friend constexpr auto operator|(Value &&value, as_closure closure)
    -> decltype(as(std::declval<Conversion &&>(), std::forward<Value>(value))) {
    return as(std::move(closure.conversion), std::forward<Value>(value));
  }
};

/** Stores a tuple for deferred concatenation. */
template <typename Right>
struct concat_closure {
  Right right;

  template <typename Left>
  constexpr auto operator()(
    Left &&left) const & -> decltype(concat(std::forward<Left>(left), right)) {
    return concat(std::forward<Left>(left), right);
  }

  template <typename Left>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Left &&left) && -> decltype(concat(std::forward<Left>(left),
      std::move(right))) {
    return concat(std::forward<Left>(left), std::move(right));
  }

  template <typename Left>
  friend constexpr auto operator|(Left &&left, concat_closure closure)
    -> decltype(concat(std::forward<Left>(left), std::declval<Right &&>())) {
    return concat(std::forward<Left>(left), std::move(closure.right));
  }
};

/** Stores a predicate for deferred `any_of` application. */
template <typename Predicate>
struct any_of_closure {
  Predicate predicate;

  template <typename Tuple>
  constexpr auto operator()(Tuple &&tuple) const & -> decltype(any_of(predicate,
    std::forward<Tuple>(tuple))) {
    return any_of(predicate, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(any_of(std::move(predicate),
      std::forward<Tuple>(tuple))) {
    return any_of(std::move(predicate), std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, any_of_closure closure)
    -> decltype(any_of(std::declval<Predicate &&>(),
      std::forward<Tuple>(tuple))) {
    return any_of(std::move(closure.predicate), std::forward<Tuple>(tuple));
  }
};

/** Stores a predicate for deferred `none_of` application. */
template <typename Predicate>
struct none_of_closure {
  Predicate predicate;

  template <typename Tuple>
  constexpr auto operator()(
    Tuple &&tuple) const & -> decltype(none_of(predicate,
    std::forward<Tuple>(tuple))) {
    return none_of(predicate, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(none_of(std::move(predicate),
      std::forward<Tuple>(tuple))) {
    return none_of(std::move(predicate), std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, none_of_closure closure)
    -> decltype(none_of(std::declval<Predicate &&>(),
      std::forward<Tuple>(tuple))) {
    return none_of(std::move(closure.predicate), std::forward<Tuple>(tuple));
  }
};

/** Stores a predicate for deferred negation. */
template <typename Predicate>
struct not_closure {
  Predicate predicate;

  template <typename... Element>
  constexpr bool operator()() const {
    return !detail::invoke_type<Element...>(this->predicate);
  }

  template <typename First, typename... Argument>
  constexpr auto operator()(First &&first, Argument &&...argument)
    const & -> decltype(not_(std::declval<const Predicate &>(),
      std::forward<First>(first),
      std::forward<Argument>(argument)...)) {
    return not_(predicate,
      std::forward<First>(first),
      std::forward<Argument>(argument)...);
  }

  template <typename First, typename... Argument>
  OMNI_CPP14_CONSTEXPR auto
    operator()(First &&first,
      Argument &&...argument) && -> decltype(not_(std::declval<Predicate &&>(),
      std::forward<First>(first),
      std::forward<Argument>(argument)...)) {
    return not_(std::move(predicate),
      std::forward<First>(first),
      std::forward<Argument>(argument)...);
  }

  template <typename Value>
  friend constexpr auto operator|(Value &&value, not_closure closure)
    -> decltype(not_(std::declval<Predicate &&>(),
      std::forward<Value>(value))) {
    return not_(std::move(closure.predicate), std::forward<Value>(value));
  }
};

/** Stores a key projection and right tuple for deferred `diff_by`. */
template <typename Key, typename Right>
struct diff_by_closure {
  Key key;
  Right right;

  template <typename Left>
  constexpr auto operator()(Left &&left) const & -> decltype(diff_by(key,
    std::forward<Left>(left),
    right)) {
    return diff_by(key, std::forward<Left>(left), right);
  }

  template <typename Left>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Left &&left) && -> decltype(diff_by(std::move(key),
      std::forward<Left>(left),
      std::move(right))) {
    return diff_by(std::move(key), std::forward<Left>(left), std::move(right));
  }

  template <typename Left>
  friend constexpr auto operator|(Left &&left, diff_by_closure closure)
    -> decltype(diff_by(std::declval<Key &&>(),
      std::forward<Left>(left),
      std::declval<Right &&>())) {
    return diff_by(std::move(closure.key),
      std::forward<Left>(left),
      std::move(closure.right));
  }
};

/** Stores a visitor for deferred `each` application. */
template <typename Visit>
struct each_closure {
  Visit visit;

  template <typename Tuple>
  constexpr auto operator()(Tuple &&tuple) const & -> decltype(each(visit,
    std::forward<Tuple>(tuple))) {
    return each(visit, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(each(std::move(visit),
      std::forward<Tuple>(tuple))) {
    return each(std::move(visit), std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, each_closure closure)
    -> decltype(each(std::declval<Visit &&>(), std::forward<Tuple>(tuple))) {
    return each(std::move(closure.visit), std::forward<Tuple>(tuple));
  }
};

/** Stores a type predicate for deferred `filter` application. */
template <typename Predicate>
struct filter_closure {
  Predicate predicate;

  template <typename Tuple>
  constexpr auto operator()(Tuple &&tuple) const & -> decltype(filter(predicate,
    std::forward<Tuple>(tuple))) {
    return filter(predicate, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(filter(std::move(predicate),
      std::forward<Tuple>(tuple))) {
    return filter(std::move(predicate), std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, filter_closure closure)
    -> decltype(filter(std::declval<Predicate &&>(),
      std::forward<Tuple>(tuple))) {
    return filter(std::move(closure.predicate), std::forward<Tuple>(tuple));
  }
};

/** Stores a visitor for deferred `map` application. */
template <typename Visit>
struct map_closure {
  Visit visit;

  template <typename Tuple>
  constexpr auto operator()(
    Tuple &&tuple) const & -> decltype(map(visit, std::forward<Tuple>(tuple))) {
    return map(visit, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(map(std::move(visit),
      std::forward<Tuple>(tuple))) {
    return map(std::move(visit), std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, map_closure closure)
    -> decltype(map(std::declval<Visit &&>(), std::forward<Tuple>(tuple))) {
    return map(std::move(closure.visit), std::forward<Tuple>(tuple));
  }
};

/** Stores a visitor and accumulator for deferred `foldl` application. */
template <typename Visit, typename Accumulator>
struct foldl_closure {
  Visit visit;
  Accumulator accumulator;

  template <typename Tuple>
  constexpr auto operator()(Tuple &&tuple) const & -> decltype(foldl(visit,
    accumulator,
    std::forward<Tuple>(tuple))) {
    return foldl(visit, accumulator, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(foldl(std::move(visit),
      std::move(accumulator),
      std::forward<Tuple>(tuple))) {
    return foldl(std::move(visit),
      std::move(accumulator),
      std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, foldl_closure closure)
    -> decltype(foldl(std::declval<Visit &&>(),
      std::declval<Accumulator &&>(),
      std::forward<Tuple>(tuple))) {
    return foldl(std::move(closure.visit),
      std::move(closure.accumulator),
      std::forward<Tuple>(tuple));
  }
};

/** Store a visitor and initial result for deferred try_fold application. */
template <typename Visit, typename Result>
struct try_fold_closure {
  Visit visit;
  Result initial;

  template <typename Tuple>
  constexpr auto operator()(Tuple &&tuple) const &
    -> decltype(try_fold(visit, initial, std::forward<Tuple>(tuple))) {
    return try_fold(visit, initial, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto operator()(Tuple &&tuple) &&
    -> decltype(try_fold(std::move(visit), std::move(initial),
      std::forward<Tuple>(tuple))) {
    return try_fold(std::move(visit), std::move(initial),
      std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, try_fold_closure closure)
    -> decltype(try_fold(std::declval<Visit &&>(),
      std::declval<Result &&>(),
      std::forward<Tuple>(tuple))) {
    return try_fold(std::move(closure.visit), std::move(closure.initial),
      std::forward<Tuple>(tuple));
  }
};

/** Stores a visitor and accumulator for deferred `foldr` application. */
template <typename Visit, typename Accumulator>
struct foldr_closure {
  Visit visit;
  Accumulator accumulator;

  template <typename Tuple>
  constexpr auto operator()(Tuple &&tuple) const & -> decltype(foldr(visit,
    accumulator,
    std::forward<Tuple>(tuple))) {
    return foldr(visit, accumulator, std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  OMNI_CPP14_CONSTEXPR auto
    operator()(Tuple &&tuple) && -> decltype(foldr(std::move(visit),
      std::move(accumulator),
      std::forward<Tuple>(tuple))) {
    return foldr(std::move(visit),
      std::move(accumulator),
      std::forward<Tuple>(tuple));
  }

  template <typename Tuple>
  friend constexpr auto operator|(Tuple &&tuple, foldr_closure closure)
    -> decltype(foldr(std::declval<Visit &&>(),
      std::declval<Accumulator &&>(),
      std::forward<Tuple>(tuple))) {
    return foldr(std::move(closure.visit),
      std::move(closure.accumulator),
      std::forward<Tuple>(tuple));
  }
};

/** Store `conversion` for later call or pipe application. */
template <typename Conversion>
constexpr as_closure<Conversion> as(Conversion conversion) {
  return as_closure<Conversion>{std::move(conversion)};
}

/** Store construction of an explicitly selected type for later application. */
template <typename To>
constexpr as_closure<type_t<To>> as() {
  return as(type_t<To>{});
}

/** Store CTAD or its decayed-argument fallback for later application. */
template <template <typename...> class Template>
constexpr auto as() //
  -> as_closure<decltype(detail::type_template_constructor<Template>())> {
  return as(detail::type_template_constructor<Template>());
}

#if defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
/** Store type-and-size class-template deduction for later application. */
template <template <typename, std::size_t> class Template>
constexpr auto as() //
  -> as_closure<decltype(detail::type_size_template_constructor<Template>())> {
  return as(detail::type_size_template_constructor<Template>());
}
#endif

/** Store `visit` for later call or pipe application to a tuple-like object. */
template <typename Visit>
constexpr each_closure<Visit> each(Visit visit) {
  return each_closure<Visit>{std::move(visit)};
}

/** Store a stateless, default-constructible predicate for tuple filtering.
 * Its value call returns a Boolean constant type; constexpr
 * operator()<Element>() is also supported. Selected values retain their order
 * and are forwarded into an owning tuple on call or pipe application. */
template <typename Predicate>
constexpr filter_closure<Predicate> filter(Predicate predicate) {
  return filter_closure<Predicate>{std::move(predicate)};
}

/** Store a unary type trait for later call or pipe application. */
template <template <typename> class Predicate>
constexpr filter_closure<detail::unary_trait_predicate<Predicate>> filter() {
  return {detail::unary_trait_predicate<Predicate>{}};
}

#if OMNI_FN_HAS_NTTP_UNARY
/** Store a C++20 structural predicate value for later call or pipe application. */
template <auto Predicate>
constexpr auto filter() {
  return filter(nttp_unary<Predicate>());
}
#endif

/** Store `visit` for later call or pipe application to a tuple-like object. */
template <typename Visit>
constexpr map_closure<Visit> map(Visit visit) {
  return map_closure<Visit>{std::move(visit)};
}

/** Store `visit` and `accumulator` for later left-fold application. */
template <typename Visit, typename Accumulator>
constexpr foldl_closure<Visit, Accumulator> foldl(Visit visit,
  Accumulator accumulator) {
  return foldl_closure<Visit, Accumulator>{
    std::move(visit),
    std::move(accumulator),
  };
}

/** Bind a visitor and initial result for a later call or pipe. */
OMNI_CONSTRAINED_TEMPLATE((typename Visit, typename Result),
  (traits::is_expected_like<Result>::value
    && detail::has_fold_and_then<Result>::value))
constexpr try_fold_closure<Visit, Result> try_fold(Visit visit,
  Result initial) {
  return {std::move(visit), std::move(initial)};
}

/** Store `visit` and `accumulator` for later right-fold application. */
template <typename Visit, typename Accumulator>
constexpr foldr_closure<Visit, Accumulator> foldr(Visit visit,
  Accumulator accumulator) {
  return foldr_closure<Visit, Accumulator>{
    std::move(visit),
    std::move(accumulator),
  };
}

/** Store `right` for later concatenation with a tuple-like object. */
template <typename Right>
constexpr concat_closure<compat::decay_t<Right>> concat(Right &&right) {
  return concat_closure<compat::decay_t<Right>>{
    std::forward<Right>(right),
  };
}

/** Store `predicate` for later `any_of` application. */
template <typename Predicate>
constexpr any_of_closure<Predicate> any_of(Predicate predicate) {
  return any_of_closure<Predicate>{std::move(predicate)};
}

/** Store `predicate` for later `none_of` application. */
template <typename Predicate>
constexpr none_of_closure<Predicate> none_of(Predicate predicate) {
  return none_of_closure<Predicate>{std::move(predicate)};
}

/** Store `predicate` for later negated call or type-predicate application. */
OMNI_CONSTRAINED_TEMPLATE((typename Predicate),
  (!detail::is_predicate<Predicate>::value))
constexpr not_closure<Predicate> not_(Predicate predicate) {
  return not_closure<Predicate>{std::move(predicate)};
}

/** Store `key` and `right` for later tuple difference application. */
template <typename Key, typename Right>
constexpr diff_by_closure<Key, compat::decay_t<Right>> diff_by(Key key,
  Right &&right) {
  return diff_by_closure<Key, compat::decay_t<Right>>{
    std::move(key),
    std::forward<Right>(right),
  };
}

} // namespace fn
} // namespace omni
