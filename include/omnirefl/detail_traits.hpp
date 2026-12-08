#pragma once

// Implementation of the reflection-independent public traits.
#include <omnirefl/compat.hpp>

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace traits {

namespace detail {

using compat::get;

// std::get<I> diagnoses out-of-range tuple indices outside SFINAE. Check an
// advertised tuple size first; ADL-only pairs need not advertise tuple_size.
template <typename T, typename = void>
struct pair_size_allows_access: std::true_type {};

template <typename T>
struct pair_size_allows_access<T, compat::void_t<
  decltype(std::tuple_size<T>::value)>>:
    compat::bool_constant<(2 <= std::tuple_size<T>::value)> {};

template <typename T, typename = void>
struct pair_like_impl: std::false_type {};

template <typename T>
struct pair_like_impl<T, compat::void_t<
  compat::enable_if_t<pair_size_allows_access<T>::value>,
  decltype(get<0>(std::declval<const T &>())),
  decltype(get<1>(std::declval<const T &>()))>>: std::true_type {};

#if defined(__cpp_concepts) && 201907L <= __cpp_concepts
template <typename T>
concept expected_like_impl = requires(T &&value, const T &constant) {
  typename T::value_type;
  typename T::error_type;
  requires std::is_convertible<decltype(constant.has_value()), bool>::value;
  requires std::is_same<compat::remove_cvref_t<decltype(
    std::move(value).value())>,
    compat::remove_cv_t<typename T::value_type>>::value;
  requires std::is_same<compat::remove_cvref_t<decltype(*std::move(value))>,
    compat::remove_cv_t<typename T::value_type>>::value;
  requires std::is_same<compat::remove_cvref_t<decltype(
    std::move(value).error())>,
    compat::remove_cv_t<typename T::error_type>>::value;
};
#else
template <typename T, typename = void>
struct expected_like_impl: std::false_type {};

template <typename T>
struct expected_like_impl<T, compat::void_t<typename T::value_type,
  typename T::error_type,
  decltype(std::declval<const T &>().has_value()),
  decltype(std::declval<T &&>().value()),
  decltype(*std::declval<T &&>()),
  decltype(std::declval<T &&>().error())>>:
    compat::conjunction<
      std::is_convertible<decltype(std::declval<const T &>().has_value()), bool>,
      std::is_same<compat::remove_cvref_t<decltype(
        std::declval<T &&>().value())>,
        compat::remove_cv_t<typename T::value_type>>,
      std::is_same<compat::remove_cvref_t<decltype(
        *std::declval<T &&>())>,
        compat::remove_cv_t<typename T::value_type>>,
      std::is_same<compat::remove_cvref_t<decltype(
        std::declval<T &&>().error())>,
        compat::remove_cv_t<typename T::error_type>>> {};

#endif

// Function templates cannot be partially specialized, so the public `is`
// overloads delegate template-shape matching to these class templates.
template <template <typename...> class, typename>
struct is_type_template_specialization: std::false_type {};

template <template <typename...> class Template, typename... Argument>
struct is_type_template_specialization<Template, Template<Argument...>>:
    std::true_type {};

template <template <bool...> class, typename>
struct is_bool_template_specialization: std::false_type {};

template <template <bool...> class Template, bool... Value>
struct is_bool_template_specialization<Template, Template<Value...>>:
    std::true_type {};

template <template <typename T, T> class, typename>
struct is_type_value_template_specialization: std::false_type {};

#if defined(__cpp_nontype_template_parameter_auto)
// auto also matches independent value-parameter types, e.g. array<int, size_t>.
template <template <typename T, T> class Template, typename Type, auto Value>
struct is_type_value_template_specialization<Template, Template<Type, Value>>:
    std::true_type {};
#else
// C++11 can match a constant whose type is the preceding template parameter.
template <template <typename T, T> class Template, typename Type, Type Value>
struct is_type_value_template_specialization<Template, Template<Type, Value>>:
    std::true_type {};
#endif

template <template <typename...> class Left,
  template <typename...> class Right>
struct is_same_template: std::false_type {};

template <template <typename...> class Template>
struct is_same_template<Template, Template>: std::true_type {};

// Detects the result selected by the type-parameter-only `fn::ctad` overload.
// Valid specializations expose the result as `type`.
template <template <typename...> class Template,
  typename Enable,
  typename... Values>
struct type_template_construct_result_impl: std::false_type {};

#if defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
template <template <typename...> class Template, typename... Values>
struct type_template_construct_result_impl<Template,
  compat::void_t<decltype(Template{std::declval<Values>()...})>,
  Values...>: std::true_type {
  using type = decltype(Template{std::declval<Values>()...});
};
#else
template <template <typename...> class Template, typename... Values>
struct type_template_construct_result_impl<Template,
  compat::void_t<decltype(Template<compat::decay_t<Values>...>{
    std::declval<Values>()...})>,
  Values...>: std::true_type {
  using type = Template<compat::decay_t<Values>...>;
};
#endif

template <template <typename...> class Template, typename... Values>
struct type_template_construct_result:
    type_template_construct_result_impl<Template, void, Values...> {};

// Detects the CTAD result selected by the type-and-size `fn::ctad` overload.
// It remains invalid when deduction guides are unavailable.
template <template <typename, std::size_t> class Template,
  typename Value,
  typename = void>
struct type_size_template_construct_result: std::false_type {};

#if defined(__cpp_deduction_guides) && 201703L <= __cpp_deduction_guides
template <template <typename, std::size_t> class Template, typename Value>
struct type_size_template_construct_result<Template,
  Value,
  compat::void_t<decltype(Template{std::declval<Value>()})>>: std::true_type {
  using type = decltype(Template{std::declval<Value>()});
};
#endif

} // namespace detail

} // namespace traits
} // namespace omni
