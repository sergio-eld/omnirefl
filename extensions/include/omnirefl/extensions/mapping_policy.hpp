#pragma once

/** Enum, record, and range mapping policies shared by protocol extensions.
 * Policies contain field selection, aliases, and value-preserving validation;
 * they do not depend on generated metadata or a document backend.
 * See docs/CONVENTIONS.md, functional data-member updates. */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/extensions/impl/mapping_policy.hpp>
#include <omnirefl/extensions/impl/tdm_mapping_policy.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/functional.hpp>
#include <omnirefl/traits.hpp>

#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace mapping {

/** Alias lists must be tuples of static strings. */
template <typename Aliases>
struct valid_alias_list: std::false_type {};

template <typename... Aliases>
struct valid_alias_list<std::tuple<Aliases...>>:
    compat::conjunction<traits::is_static_string<Aliases>...> {};

/** Alias tables must be tuples of static-string key/alias-list pairs. */
template <typename Aliases>
struct valid_alias_strings: std::false_type {};

// MSVC's C++14 mode does not deduce the empty simultaneous template packs.
template <>
struct valid_alias_strings<std::tuple<>>: std::true_type {};

template <typename... String, typename... Aliases,
  template <typename, typename> class... Pair>
struct valid_alias_strings<std::tuple<Pair<String, Aliases>...>>:
    compat::conjunction<traits::is_pair_like<Pair<String, Aliases>>...,
      traits::is_static_string<String>...,
      valid_alias_list<Aliases>...> {};

/** Name overrides must pair static-string keys with static-string values. */
template <typename Overrides>
struct valid_override_strings: std::false_type {};

template <typename... Keys, typename... Values>
struct valid_override_strings<std::tuple<std::pair<Keys, Values>...>>:
    compat::conjunction<traits::is_static_string<Keys>...,
      traits::is_static_string<Values>...> {};

/** Apply overrides, then check supplied primary names and aliases together.
 * The policy check uses declared names; enum binding adds every enumerator. */
template <typename Aliases, typename Overrides = std::tuple<>>
struct non_overlapping_aliases;

template <typename... Pairs, typename Overrides>
struct non_overlapping_aliases<std::tuple<Pairs...>, Overrides> {
  using table = detail::policy_names<std::tuple<Pairs...>, Overrides>;
  static constexpr bool value =
    omni::detail::dictionary::unique_keys(table::external_names())
    && detail::unoverridden_names_clear(table::get(),
      table::override_keys(),
      table::external_names());
};

/** Enum names and their accepted aliases. */
template <typename NameOverrides = std::tuple<>,
  typename AliasesByName = std::tuple<>>
struct enum_policy_t:
    detail::tdm_for_enum_policy<NameOverrides, AliasesByName> {
  using tdm_provider =
    detail::tdm_for_enum_policy<NameOverrides, AliasesByName>;

  static_assert(valid_override_strings<NameOverrides>::value,
    "Enum name overrides require static-string keys and values");
  static_assert(unique_keys<NameOverrides>::value,
    "Enum override keys must be unique");

  /** Replacement input/output names; unspecified enumerators keep their names.
   * An overridden C++ name is accepted only if explicitly listed as an alias.
   * Keys and replacements are compile-time string tokens;
   * `OMNI_META_STRING` supplies compatible tokens. Keys must be unique, and
   * replacements must not overlap other effective names or aliases. */
  // name_overrides :: {enumerator_name: external_name}
  NameOverrides name_overrides OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_name_overrides;

  static_assert(valid_alias_strings<AliasesByName>::value,
    "Enum aliases require pairs of static-string keys and alias tuples");
  static_assert(unique_keys<AliasesByName>::value,
    "Enum alias keys must be unique");
  static_assert(non_overlapping_aliases<AliasesByName, NameOverrides>::value,
    "Enum names and aliases must not overlap");

  /** Additional input names for each C++ enumerator name.
   * Keys and aliases are static strings; alias lists are tuples.
   * Aliases must not overlap effective primary names or one another. */
  // aliases_by_name :: {enumerator_name: [alias]}
  AliasesByName aliases_by_name OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_aliases_by_name;

// Ad hoc: classes with bases are not aggregates before C++17. These
// constructors preserve field initialization in the older standards.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr enum_policy_t() = default;

  OMNI_CONSTRAINED_TEMPLATE(
    (typename Names = NameOverrides, typename Value = AliasesByName),
    (std::is_constructible<NameOverrides, Names &&>::value
      && std::is_constructible<AliasesByName, Value &&>::value))
  constexpr enum_policy_t(Names &&names, Value &&value = Value{})
      : name_overrides(std::forward<Names>(names))
      , aliases_by_name(std::forward<Value>(value)) {}
#endif
};

/** Record field selection, aliases, validation, defaults, and null output.
 * Predicates are stateless, default-constructible, and return Boolean traits.
 * Validators preserve successfully checked values; Error is interpreted by
 * the consuming extension. Type-carried keys such as OMNI_META_STRING("age")
 * let an extension select a field before instantiating a generic validator.
 *
 * All table keys refer to the original C++ declaration. Effective primary
 * names and aliases must be disjoint. Deserialization excludes static members.
 */
template <typename FilterFields =
            decltype(omni::fn::is_non_static && omni::fn::is_non_functional),
  typename NameOverrides = std::tuple<>,
  typename AliasesByName = std::tuple<>,
  typename ValidateFields = std::tuple<>,
  typename Finalize = omni::fn::identity,
  typename KeepNulls = compat::monostate,
  typename DefaultsByName = std::tuple<>>
struct record_policy_t:
    detail::record_policy_updates<FilterFields,
      NameOverrides,
      AliasesByName,
      ValidateFields,
      Finalize,
      KeepNulls,
      DefaultsByName> {
  using tdm_provider = detail::record_policy_updates<FilterFields,
    NameOverrides,
    AliasesByName,
    ValidateFields,
    Finalize,
    KeepNulls,
    DefaultsByName>;

  /** Unary predicate selecting fields to map; defaults to
   * `fn::is_non_static && fn::is_non_functional`. */
  // filter_fields :: field_meta_like -> bool_constant
  FilterFields filter_fields OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_filter_fields;

  static_assert(valid_override_strings<NameOverrides>::value,
    "Record name overrides require static-string keys and values");
  static_assert(unique_keys<NameOverrides>::value,
    "Record override keys must be unique");

  /** Replacement input/output names; all policy tables retain C++ name keys.
   * An overridden C++ name is accepted only if explicitly listed as an alias.
   * Both names are compile-time string tokens;
   * `OMNI_META_STRING` supplies compatible tokens. */
  // name_overrides :: {field_name: external_name}
  NameOverrides name_overrides OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_name_overrides;

  static_assert(valid_alias_strings<AliasesByName>::value,
    "Record aliases require pairs of static-string keys and alias tuples");
  static_assert(unique_keys<AliasesByName>::value,
    "Record alias keys must be unique");
  static_assert(non_overlapping_aliases<AliasesByName, NameOverrides>::value,
    "Record names and aliases must not overlap");

  /** Additional input names for each C++ field name.
   * Entries pair a static-string C++ name with a tuple of static-string
   * aliases. Aliases must not overlap effective primary names or one another.
   */
  // aliases_by_name :: {field_name: [alias]}
  AliasesByName aliases_by_name OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_aliases_by_name;

  /** Validator for each named field, run after decoding; empty by default. */
  // validate_fields :: {field_name: validator}
  // validator :: T -> expected<T, Error> | with_diagnostics<T>
  ValidateFields validate_fields OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_validate_fields;

  /** Post-processes the completed record; defaults to `fn::identity`
   * (no validation). */
  // finalize :: Record -> expected<Record, Error> | with_diagnostics<Record>
  Finalize finalize OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_finalize;

  static_assert(std::is_same<compat::monostate, KeepNulls>::value
      || std::is_same<bool, KeepNulls>::value
      || std::is_same<std::false_type, KeepNulls>::value
      || std::is_same<std::true_type, KeepNulls>::value,
    "record_policy_t keep_nulls must be compat::monostate, bool, "
    "or compat::bool_constant");

  /** Output policy for empty optional fields; ignored by input mappings.
   * `compat::monostate` inherits the output configuration. A `bool` or
   * `compat::bool_constant` overrides it: true keeps nulls, false omits. */
  KeepNulls keep_nulls OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_keep_nulls;

  /** Values produced for missing input fields, before field validation.
   * Supplied nulls and invalid values do not use these defaults.
   * Metadata-aware invocation takes precedence when both forms are supported. */
  // defaults_by_name :: {field_name: (() -> T) | (field_meta -> T)}
  DefaultsByName defaults_by_name OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_defaults_by_name;

// Before C++17, aggregate bases need constructors for constexpr tdm_ updates.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr record_policy_t()
      : filter_fields{}
      , name_overrides{}
      , aliases_by_name{}
      , validate_fields{}
      , finalize{}
      , keep_nulls{}
      , defaults_by_name{} {}

  template <typename Filter,
    typename Names,
    typename Aliases,
    typename Validators,
    typename Finish,
    typename Nulls,
    typename Defaults>
  constexpr record_policy_t(Filter &&filter,
    Names &&names,
    Aliases &&aliases,
    Validators &&validators,
    Finish &&finish,
    Nulls &&nulls,
    Defaults &&defaults)
      : filter_fields(std::forward<Filter>(filter))
      , name_overrides(std::forward<Names>(names))
      , aliases_by_name(std::forward<Aliases>(aliases))
      , validate_fields(std::forward<Validators>(validators))
      , finalize(std::forward<Finish>(finish))
      , keep_nulls(std::forward<Nulls>(nulls))
      , defaults_by_name(std::forward<Defaults>(defaults)) {}
#endif
};

/** Output policy for empty optional elements or mapped values.
 * Input mappings ignore this policy. */
template <typename KeepNulls = compat::monostate>
struct range_policy_t:
    detail::tdm_for_range_policy<KeepNulls> {
  using tdm_provider = detail::tdm_for_range_policy<KeepNulls>;

  /** `compat::monostate` inherits the output configuration. A `bool` or
   * `compat::bool_constant` overrides it: true keeps nulls, false omits. */
  KeepNulls keep_nulls OMNI_CPP14_DEFAULT_INIT();
  using tdm_provider::tdm_keep_nulls;

  static_assert(std::is_same<compat::monostate, KeepNulls>::value
      || std::is_same<bool, KeepNulls>::value
      || std::is_same<std::false_type, KeepNulls>::value
      || std::is_same<std::true_type, KeepNulls>::value,
    "range_policy_t keep_nulls must be compat::monostate, bool, "
    "or compat::bool_constant");

// Ad hoc: aggregate bases need constructors before C++17.
#if !defined(__cpp_aggregate_bases) || 201603L > __cpp_aggregate_bases
  constexpr range_policy_t() : keep_nulls{} {}

  OMNI_CONSTRAINED_TEMPLATE((typename Value = KeepNulls),
    (std::is_constructible<KeepNulls, Value &&>::value))
  constexpr range_policy_t(Value &&value)
    : keep_nulls(std::forward<Value>(value)) {}
#endif
};

/** Whether T specializes enum_policy_t, ignoring cv/ref qualifiers. */
template <typename T>
struct is_enum_policy:
    compat::bool_constant<
      traits::is_specialization_of<enum_policy_t, T>()> {};

/** Whether T specializes record_policy_t, ignoring cv/ref qualifiers. */
template <typename T>
struct is_record_policy:
    compat::bool_constant<
      traits::is_specialization_of<record_policy_t, T>()> {};

/** Whether T specializes range_policy_t, ignoring cv/ref qualifiers. */
template <typename T>
struct is_range_policy:
    compat::bool_constant<
      traits::is_specialization_of<range_policy_t, T>()> {};

// C++14 adds variable templates for trait values.
#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
template <typename T>
constexpr bool is_enum_policy_v = is_enum_policy<T>::value;

template <typename T>
constexpr bool is_record_policy_v = is_record_policy<T>::value;

template <typename T>
constexpr bool is_range_policy_v = is_range_policy<T>::value;
#endif

// C++20 concepts expose the same policy contracts.
#if defined(__cpp_concepts) && 201907L <= __cpp_concepts
template <typename T>
concept enum_policy_like = is_enum_policy<T>::value;

template <typename T>
concept record_policy_like = is_record_policy<T>::value;

template <typename T>
concept range_policy_like = is_range_policy<T>::value;
#endif

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr enum_policy_t<> enum_policy{};
inline constexpr record_policy_t<> record_policy{};
inline constexpr range_policy_t<> range_policy{};
#else
static constexpr const enum_policy_t<> &enum_policy =
  compat::detail::shared_state<enum_policy_t<>>::value;
static constexpr const record_policy_t<> &record_policy =
  compat::detail::shared_state<record_policy_t<>>::value;
static constexpr const range_policy_t<> &range_policy =
  compat::detail::shared_state<range_policy_t<>>::value;
#endif

/** (QoL) Compile-time C++-name/replacement-name pairs.
 * names_dict :: (pair, ...) -> {cpp_name: external_name}
 * Both sides must be compile-time string tokens.
 */
OMNI_CONSTRAINED_TEMPLATE((typename... Keys, typename... Values),
  (valid_override_strings<std::tuple<std::pair<Keys, Values>...>>::value))
constexpr auto names_dict(const std::pair<Keys, Values> &...pairs)
  -> std::tuple<std::pair<Keys, Values>...> {
  return {pairs...};
}

/** Resolve an output/primary input name; unspecified names are unchanged. */
OMNI_CONSTRAINED_TEMPLATE((typename Names),
  (valid_override_strings<Names>::value))
OMNI_CPP14_CONSTEXPR compat::string_view resolve_name(const Names &overrides,
  compat::string_view name) {
  return detail::resolve_name(overrides, name);
}

/** (QoL) Field-name/validator pairs.
 * validators_dict :: (pair, ...) -> {field_name: validator}
 * Borrowed names must outlive uses of the policy. */
template <typename... Groups>
constexpr auto validators_dict(Groups &&...groups)
  -> std::tuple<compat::decay_t<Groups>...> {
  return {std::forward<Groups>(groups)...};
}

/** (QoL) Field-name/default-producer pairs.
 * defaults_dict :: (pair, ...) -> {field_name: producer}
 * Borrowed names must outlive uses of the policy. */
template <typename... Pairs>
constexpr auto defaults_dict(Pairs &&...pairs)
  -> std::tuple<compat::decay_t<Pairs>...> {
  return {std::forward<Pairs>(pairs)...};
}

/** Alias-to-canonical-name lookup.
 * Standalone callable resolvers and flat groups are also accepted.
 * Record and enum policy members require static tables. */
template <typename Aliases>
auto resolve_alias(const Aliases &aliases, compat::string_view alias)
  -> decltype(detail::resolve_alias(aliases, alias, 0)) {
  return detail::resolve_alias(aliases, alias, 0);
}

/** Canonical-name existence and disjoint aliases against known names.
 * Opaque callable resolvers cannot be inspected and retain responsibility for
 * their returned names. Tuple-like dictionaries are fully checked. */
OMNI_CONSTRAINED_TEMPLATE((typename Names, typename Aliases),
  (!compat::is_invocable<const Aliases &, compat::string_view>::value
    && !valid_alias_strings<Aliases>::value))
OMNI_CPP14_CONSTEXPR bool valid_aliases(const Names &names,
  const Aliases &aliases) {
  return detail::valid_alias_groups(names,
    aliases,
    compat::make_index_sequence<std::tuple_size<Aliases>::value>{});
}

/** Check static alias tables against the declared C++ names. */
OMNI_CONSTRAINED_TEMPLATE((typename Names, typename Aliases),
  (valid_alias_strings<Aliases>::value))
OMNI_CPP14_CONSTEXPR bool valid_aliases(const Names &names,
  const Aliases &aliases) {
  return unique_keys<Aliases>::value && non_overlapping_aliases<Aliases>::value
    && detail::aliases_match_names(names, aliases, std::tuple<>{});
}

/** Opaque resolvers retain responsibility for valid, unambiguous aliases. */
OMNI_CONSTRAINED_TEMPLATE((typename Names, typename Aliases),
  (compat::is_invocable<const Aliases &, compat::string_view>::value))
constexpr bool valid_aliases(const Names &, const Aliases &) { return true; }

/** Check enum name overrides and disjoint aliases against C++ names. */
OMNI_CONSTRAINED_TEMPLATE((typename Names, typename Policy),
  (is_enum_policy<Policy>::value))
OMNI_CPP14_CONSTEXPR bool valid_enum_policy(const Names &names,
  const Policy &policy) {
  return detail::check_policy_names(names, policy);
}

/** Check dictionary names and aliases against known field names.
 * Pass `type<T>` with generated metadata enabled for record callback checks. */
template <typename Names, typename Policy>
OMNI_CPP14_CONSTEXPR bool valid_record_policy(const Names &names,
  const Policy &policy) {
  return detail::check_record_policy_names(names, policy,
    detail::valid_record_tables<Policy>{});
}

} // namespace mapping

namespace reflected_scope {
namespace fn {

/** (QoL) Copy a field's accessible declared member initializer.
 * from_member_initializer :: field_meta -> field_value
 * Requires `has_default_value_access()` and a copyable field value. Uses the
 * cached value exposed by reflection; never substitutes `T{}` or constructs
 * the enclosing record. */
struct from_member_initializer_t {
  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (Field::has_default_value_access()
      && std::is_copy_constructible<typename Field::type>::value))
  auto operator()(Field) const -> typename Field::type {
    return Field::default_value();
  }
};

#if defined(__cpp_inline_variables) && 201606L <= __cpp_inline_variables
inline constexpr from_member_initializer_t from_member_initializer{};
#else
static constexpr const from_member_initializer_t &from_member_initializer =
  compat::detail::shared_state<from_member_initializer_t>::value;
#endif

} // namespace fn
} // namespace reflected_scope
} // namespace omni

// Record-aware checks require generated metadata; plain policy configuration
// remains available without instrumentation.
#if defined(OMNI_TOOL_RUN) \
  || defined(OMNI_INCLUDED_GENERATED_REFLECTION_HEADER)
#  include <omnirefl/extensions/impl/record_policy.hpp>

namespace omni {
namespace mapping {

/** (QoL) Check policy names and callback contracts against a record.
 * Does not invoke validators or the finalizer. Typed dictionary keys avoid
 * probing a generic validator against unrelated fields.
 * Use with `static_assert` from C++14 when the policy is constant-evaluable;
 * C++11 and runtime policies can use the Boolean result at runtime. */
OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Policy),
  (is_record_policy<Policy>::value))
constexpr bool valid_record_policy(omni::type_t<Record> type,
  const Policy &policy) {
  return omni::reflected_call(omni::fn::instrumented_validation(
    reflected_scope::detail::record_policy_check<Policy>{policy}), type);
}

} // namespace mapping
} // namespace omni
#endif

// TODO: [high] Add shared name overrides: fields/enumerators for input and
// output, types for schema/component names. Keep aliases as additional input
// names; check collisions and retain C++ names as policy keys.

// TODO: [medium] Consider initializer access with restricted construction or
// noncopyable values. Keep inaccessible member initializers explicit failures;
// never substitute T{}.

// TODO: [medium] Explore lazy dependent-field validation only if it offers
// practical benefits over record finalization; dependency ordering and sibling
// branch dependencies could substantially complicate the interface.

// TODO: [medium] Consider direct-value tdm_ overloads. Unary callable values
// can also be updaters: passing fn::identity{} to tdm_finalize could retain
// the old finalizer or replace it
// with the no-op finalizer. Resolve that interpretation before adding
// overloads.
