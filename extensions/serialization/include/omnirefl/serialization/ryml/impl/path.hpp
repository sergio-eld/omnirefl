#pragma once

#include <cstddef>
#include <tuple>
#include <type_traits>

namespace omni {
namespace ryml {
namespace detail {

// The schema path is part of the state type. For segment { point start, end },
// the compiler would normally instantiate a point reader for each path:
//
//   read<point, root.start>(node["start"])
//   read<point, root.end>(node["end"])
//
// If all reachable mappings ignore the prefix, both calls can share one reader:
//
//   read<point, root>(node["start"])
//   read<point, root>(node["end"])
//
// The document nodes stay distinct, so errors still identify the failing point.
// A custom reader for point.x could distinguish root.start.x from root.end.x.
// In that case the enclosing point must keep its path too.
//
// Pseudocode for state_schema<Record>::field in shared.hpp:
//
//   if depth == limit: return depth_exceeded
//   remaining = limit - depth - 1
//   if path_independent(selector, field.type, remaining):
//       return child_state(field, path = root)
//   return child_state(field, path = parent.path + "." + field.name)
//
// The query has no path argument. The compiler reuses the answer for the same
// selector, field type and remaining depth across all occurrences.

// Optional unwrapping preserves depth. Custom adapters can refer back to
// themselves, so only unwrap the built-in optional for path sharing.
template <typename Selector, typename T, std::size_t Remaining>
struct independent_optional: std::false_type {};

template <typename Selector, typename T, std::size_t Remaining>
struct independent_optional<Selector, compat::optional<T>, Remaining>:
    path_independent<Selector, T, Remaining> {};

// A variant visits its active alternative at the same schema path and depth.
// Only the built-in variant guarantees which types the visitor can receive.
template <typename Selector, typename T, std::size_t Remaining>
struct independent_variant: std::false_type {};

template <typename Selector, std::size_t Remaining, typename... Alternatives>
struct independent_variant<Selector, compat::variant<Alternatives...>, Remaining>:
    compat::conjunction<
      path_independent<Selector, Alternatives, Remaining>...> {};

// Delay range-specific queries until lookup actually selects a range mapper.
// Even testing for a mapped type can instantiate an unrelated user adapter.
template <typename Selector, typename T, std::size_t Remaining, typename = void>
struct independent_element:
    path_independent<Selector, compat::range_value_t<T>, Remaining> {};

// Key conversion uses adapters or the selected enum policy. Only the mapped
// value receives a child state.
template <typename Selector, typename T, std::size_t Remaining>
struct independent_element<Selector, T, Remaining,
  compat::enable_if_t<traits::is_key_value<T>::value>>:
    path_independent<Selector, traits::mapped_type_t<T>, Remaining> {};

template <typename Selector, typename T, std::size_t Remaining>
struct independent_record {
  template <typename... F>
  static constexpr bool fields(omni::type_t<std::tuple<
    omni::data_member_meta_t<F>...>>) {
    return compat::conjunction<path_independent<Selector,
      typename omni::data_member_meta_t<F>::type, Remaining>...>::value;
  }

  // Both default record mappers select non-static, non-functional members.
  static constexpr bool value = fields(omni::type_t<
    reflected_scope::detail::readable_record_fields_t<T,
      mapping::record_policy_t<>>>{});
};

// Check the selected mapping from the leaves up. A custom selector can
// inspect the path even when it ultimately returns a built-in mapper.
// REFACTORME: [high] Allow path sharing for type-only custom selection.
// A forwarding selector currently duplicates entire record subtrees. Sharing
// requires both the selector and all reachable mappers to ignore the prefix.
//
//   path_independent(selector, T, remaining):
//       if selector is custom: return false
//       match lookup(selector, T):
//           built-in scalar: return true
//           built-in optional:
//               return path_independent(selector, T.value_type, remaining)
//           built-in variant:
//               return all(path_independent(selector, alternative, remaining)
//                          for alternative in T.alternatives)
//           record or range:
//               if remaining == 0: return true
//               return all(path_independent(selector, child, remaining - 1)
//                          for child in mapped_child_types(T))
//           otherwise: return false
//
// Short-circuit at zero to bound recursive records and avoid looking up
// unreachable fields.
template <typename Selector, typename T, std::size_t Remaining, typename Mapper>
using independent_mapper = typename traits::select<
  traits::case_<std::is_arithmetic<T>::value
      || std::is_same<Mapper, map_string_node_t<>>::value
      || std::is_same<Mapper, map_string_like_t>::value
      || std::is_same<Mapper, reflected_scope::map_node_to_enum_t<>>::value
      || std::is_same<Mapper, reflected_scope::map_enum_t<>>::value,
    std::true_type>,
  traits::case_<std::is_same<Mapper, map_value_node_t<>>::value
      || std::is_same<Mapper, map_optional_like_t>::value,
    independent_optional<Selector, T, Remaining>>,
  traits::case_<std::is_same<Mapper, map_node_to_variant_like_t>::value
      || std::is_same<Mapper, map_variant_like_t>::value,
    independent_variant<Selector, T, Remaining>>,
  traits::case_<std::is_same<Mapper, map_range_node_t<>>::value
      || std::is_same<Mapper, map_range_t<>>::value,
    compat::disjunction<compat::bool_constant<Remaining == 0>,
      independent_element<Selector, T, Remaining - 1>>>,
  traits::case_<std::is_same<Mapper, reflected_scope::map_object_node_t<>>::value
      || std::is_same<Mapper, reflected_scope::map_record_t<>>::value,
    compat::disjunction<compat::bool_constant<Remaining == 0>,
      independent_record<Selector, T, Remaining - 1>>>,
  std::false_type>::type;

// Only the default selectors choose by type alone. Look up the original T
// so qualified reader registrations still match. For the structural checks,
// follow each direction's default mapping rules.
template <typename T, std::size_t Remaining>
struct path_independent<reflected_scope::mapping_to_type_t, T, Remaining>:
    independent_mapper<reflected_scope::mapping_to_type_t,
      compat::remove_cv_t<T>, Remaining,
      decltype(reflected_scope::mapping_to_type(omni::type_t<T>{}))> {};

template <typename T, std::size_t Remaining>
struct path_independent<reflected_scope::mapping_from_type_t, T, Remaining>:
    independent_mapper<reflected_scope::mapping_from_type_t,
      compat::remove_cvref_t<T>, Remaining,
      decltype(reflected_scope::mapping_from_type(omni::type_t<T>{}))> {};

} // namespace detail
} // namespace ryml
} // namespace omni
