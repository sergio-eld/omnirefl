#pragma once

#include <omnirefl/compat.hpp>

namespace omni {
namespace fn {
namespace detail {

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
} // namespace fn
} // namespace omni
