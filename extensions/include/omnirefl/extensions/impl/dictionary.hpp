#pragma once

#include <omnirefl/extensions/static_string.hpp>

#include <array>
#include <tuple>
#include <type_traits>
#include <utility>

namespace omni {
namespace detail {
namespace dictionary {

using omni::compat::get;

template <typename Pair>
using key_type = omni::compat::remove_cvref_t<decltype(
  get<0>(std::declval<const Pair &>()))>;

template <typename T, typename = void>
struct is_static_string: std::false_type {};

template <typename T>
struct is_static_string<T, omni::compat::void_t<decltype(T::str()),
  omni::compat::bool_constant<(static_cast<void>(
    omni::detail::static_text_view::of<T>()), true)>>>: std::true_type {};

constexpr bool less(omni::compat::string_view left,
  omni::compat::string_view right, std::size_t index = 0) {
  return index == left.size() ? index != right.size()
    : index == right.size() ? false
    : left[index] == right[index] ? less(left, right, index + 1)
    : static_cast<unsigned char>(left[index])
      < static_cast<unsigned char>(right[index]);
}

template <std::size_t Size>
struct key_names {
  omni::compat::string_view values[Size ? Size : 1];
};

#if 201402L <= OMNI_CPLUSPLUS
// Heap sorting gives O(n log n) comparisons without allocating storage.
template <std::size_t Size>
constexpr void sift(key_names<Size> *names, std::size_t root,
  std::size_t count) {
  while (root * 2 + 1 < count) {
    auto child = root * 2 + 1;
    if (child + 1 < count
      && less(names->values[child], names->values[child + 1]))
      ++child;
    if (!less(names->values[root], names->values[child]))
      return;
    const auto saved = names->values[root];
    names->values[root] = names->values[child];
    names->values[child] = saved;
    root = child;
  }
}

template <std::size_t Size>
constexpr bool unique_keys(key_names<Size> names) {
  for (std::size_t root = Size / 2; root-- != 0;)
    sift(&names, root, Size);
  for (std::size_t count = Size; count > 1; --count) {
    const auto saved = names.values[0];
    names.values[0] = names.values[count - 1];
    names.values[count - 1] = saved;
    sift(&names, 0, count - 1);
  }
  for (std::size_t index = 1; index < Size; ++index)
    if (!less(names.values[index - 1], names.values[index]))
      return false;
  return true;
}
#else
// C++11 cannot mutate constexpr sorting storage. Split pairwise checking to
// bound recursion depth; this compatibility fallback takes O(n squared).
template <std::size_t Size>
constexpr bool unique_keys(const key_names<Size> &names,
  std::size_t begin = 0, std::size_t count = Size * Size) {
  return count == 0 ? true
    : count == 1 ? (begin / Size >= begin % Size
      || less(names.values[begin / Size], names.values[begin % Size])
      || less(names.values[begin % Size], names.values[begin / Size]))
    : unique_keys(names, begin, count / 2)
      && unique_keys(names, begin + count / 2, count - count / 2);
}
#endif

template <std::size_t Size>
constexpr std::size_t sum(const std::array<std::size_t, Size> &indices,
  std::size_t begin, std::size_t count) {
  return count == 0 ? 0 : count == 1 ? indices[begin]
    : sum(indices, begin, count / 2)
      + sum(indices, begin + count / 2, count - count / 2);
}

template <typename Field, typename... Pairs, std::size_t... Index>
constexpr std::size_t index(compat::index_sequence<Index...>) {
  return sum(std::array<std::size_t, sizeof...(Pairs)>{{
    (!less(
        detail::static_text_view::of<key_type<Pairs>>(),
        compat::string_view{Field::name()})
      && !less(compat::string_view{Field::name()},
        detail::static_text_view::of<key_type<Pairs>>())
      ? Index + 1 : 0)...}},
    0, sizeof...(Pairs));
}

// Specializing the missing case avoids instantiating get<-1> in C++11.
template <std::size_t Index, typename Tuple, typename Default>
struct selected_value {
  using type = decltype((get<1>(std::get<Index - 1>(
    std::declval<const Tuple &>()))));

  static constexpr type read(const Tuple &entries, const Default &) {
    return get<1>(std::get<Index - 1>(entries));
  }
};

template <typename Tuple, typename Default>
struct selected_value<0, Tuple, Default> {
  using type = const Default &;

  static constexpr type read(const Tuple &, const Default &fallback) {
    return fallback;
  }
};

// Lookup's result type is needed before the C++11 function body is checked.
template <typename Field, typename DefaultValue, typename... Pairs>
using selected_value_for = selected_value<index<Field, Pairs...>(
  compat::make_index_sequence<sizeof...(Pairs)>{}),
  std::tuple<Pairs...>, DefaultValue>;

} // namespace dictionary
} // namespace detail
} // namespace omni
