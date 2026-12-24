#pragma once

#include <cstddef>
#include <tuple>
#include <type_traits>

namespace omni {
namespace ryml {
namespace detail {

// Optional unwrapping preserves depth. Custom adapters can refer back to
// themselves, so only unwrap the built-in optional for path sharing.
template <typename Selector, typename T, std::size_t Remaining>
struct independent_optional: std::false_type {};

template <typename Selector, typename T, std::size_t Remaining>
struct independent_optional<Selector, compat::optional<T>, Remaining>:
    path_independent<Selector, T, Remaining> {};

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

// Optional values keep the same depth. Stop before probing terminal record
// fields or range elements, including recursive references to the same type.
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
  traits::case_<std::is_same<Mapper, map_range_node_t<>>::value
      || std::is_same<Mapper, map_range_t<>>::value,
    compat::disjunction<compat::bool_constant<Remaining == 0>,
      independent_element<Selector, T, Remaining - 1>>>,
  traits::case_<std::is_same<Mapper, reflected_scope::map_object_node_t<>>::value
      || std::is_same<Mapper, reflected_scope::map_record_t<>>::value,
    compat::disjunction<compat::bool_constant<Remaining == 0>,
      independent_record<Selector, T, Remaining - 1>>>,
  std::false_type>::type;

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
