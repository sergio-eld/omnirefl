#pragma once

/** Fixed-size array with C++11 constant access to its elements.
 * C++14 and later use std::array. The C++11 aggregate has the same contiguous
 * storage and tuple interface, without relying on non-constexpr accessors. */

#include <array>

// C++14 requires constexpr const element access for std::array.
#if (defined(_MSVC_LANG) && 201402L <= _MSVC_LANG) \
  || (!defined(_MSVC_LANG) && 201402L <= __cplusplus)
namespace omni {
namespace compat {

using std::array;
using std::get;
using std::swap;

} // namespace compat
} // namespace omni
#else
#  include <algorithm>
#  include <cstddef>
#  include <cstdlib>
#  include <iterator>
#  include <stdexcept>
#  include <tuple>
#  include <type_traits>
#  include <utility>

namespace omni {
namespace compat {
namespace detail {

using std::swap;

// Match swap_ranges' ADL element swap when describing the exception contract.
template <typename T>
struct array_nothrow_swap:
    std::integral_constant<bool,
      noexcept(swap(std::declval<T &>(), std::declval<T &>()))> {};

template <typename T, std::size_t Size>
struct array_storage {
  using type = T[Size];
  static T *data(type *values) noexcept {
    return *values;
  }
  static constexpr const T *data(const type &values) noexcept {
    return values;
  }
  static void swap(type *left, type *right) noexcept(
    array_nothrow_swap<T>::value) {
    std::swap_ranges(*left, *left + Size, *right);
  }
};

// Empty arrays must not construct an otherwise unused T.
template <typename T>
struct array_storage<T, 0> {
  struct type {};
  static T *data(type *) noexcept {
    return nullptr;
  }
  static constexpr const T *data(const type &) noexcept {
    return nullptr;
  }
  static void swap(type *, type *) noexcept {}
};

[[noreturn]] inline void array_index_out_of_range() {
#  if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
  throw std::out_of_range{"array::at: index out of range"};
#  else
  std::abort();
#  endif
}

} // namespace detail

template <typename T, std::size_t Size>
struct array {
  using value_type = T;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using reference = T &;
  using const_reference = const T &;
  using pointer = T *;
  using const_pointer = const T *;
  using iterator = pointer;
  using const_iterator = const_pointer;
  using reverse_iterator = std::reverse_iterator<iterator>;
  using const_reverse_iterator = std::reverse_iterator<const_iterator>;

  typename detail::array_storage<T, Size>::type _storage;

  pointer data() noexcept {
    return detail::array_storage<T, Size>::data(&this->_storage);
  }
  constexpr const_pointer data() const noexcept {
    return detail::array_storage<T, Size>::data(this->_storage);
  }

  reference operator[](size_type index) noexcept {
    return this->data()[index];
  }
  constexpr const_reference operator[](size_type index) const noexcept {
    return this->data()[index];
  }
  reference at(size_type index) {
    if (index >= Size)
      detail::array_index_out_of_range();
    return (*this)[index];
  }
  constexpr const_reference at(size_type index) const {
    return index < Size
      ? (*this)[index]
      : (detail::array_index_out_of_range(), (*this)[index]);
  }
  reference front() noexcept {
    return (*this)[0];
  }
  constexpr const_reference front() const noexcept {
    return (*this)[0];
  }
  reference back() noexcept {
    return (*this)[Size - 1];
  }
  constexpr const_reference back() const noexcept {
    return (*this)[Size - 1];
  }

  iterator begin() noexcept {
    return this->data();
  }
  constexpr const_iterator begin() const noexcept {
    return this->data();
  }
  constexpr const_iterator cbegin() const noexcept {
    return this->data();
  }
  iterator end() noexcept {
    return Size ? this->data() + Size : this->data();
  }
  constexpr const_iterator end() const noexcept {
    return Size ? this->data() + Size : this->data();
  }
  constexpr const_iterator cend() const noexcept {
    return this->end();
  }
  reverse_iterator rbegin() noexcept {
    return reverse_iterator{this->end()};
  }
  const_reverse_iterator rbegin() const noexcept {
    return const_reverse_iterator{this->end()};
  }
  const_reverse_iterator crbegin() const noexcept {
    return this->rbegin();
  }
  reverse_iterator rend() noexcept {
    return reverse_iterator{this->begin()};
  }
  const_reverse_iterator rend() const noexcept {
    return const_reverse_iterator{this->begin()};
  }
  const_reverse_iterator crend() const noexcept {
    return this->rend();
  }

  constexpr bool empty() const noexcept {
    return Size == 0;
  }
  constexpr size_type size() const noexcept {
    return Size;
  }
  constexpr size_type max_size() const noexcept {
    return Size;
  }

  void fill(const T &value) {
    if (Size)
      std::fill(this->begin(), this->end(), value);
  }
  void swap(array &other) noexcept(
    noexcept(detail::array_storage<T, Size>::swap(nullptr, nullptr))) {
    detail::array_storage<T, Size>::swap(&this->_storage, &other._storage);
  }
};

template <typename T, std::size_t Size>
bool operator==(const array<T, Size> &left, const array<T, Size> &right) {
  return Size == 0 || std::equal(left.begin(), left.end(), right.begin());
}

template <typename T, std::size_t Size>
bool operator!=(const array<T, Size> &left, const array<T, Size> &right) {
  return !(left == right);
}

template <typename T, std::size_t Size>
bool operator<(const array<T, Size> &left, const array<T, Size> &right) {
  return Size != 0
    && std::lexicographical_compare(left.begin(),
      left.end(),
      right.begin(),
      right.end());
}

template <typename T, std::size_t Size>
bool operator>(const array<T, Size> &left, const array<T, Size> &right) {
  return right < left;
}

template <typename T, std::size_t Size>
bool operator<=(const array<T, Size> &left, const array<T, Size> &right) {
  return !(right < left);
}

template <typename T, std::size_t Size>
bool operator>=(const array<T, Size> &left, const array<T, Size> &right) {
  return !(left < right);
}

template <typename T, std::size_t Size>
void swap(array<T, Size> &left, array<T, Size> &right) noexcept(
  noexcept(left.swap(right))) {
  left.swap(right);
}

template <std::size_t Index, typename T, std::size_t Size>
constexpr T &get(array<T, Size> &value) noexcept {
  static_assert(Index < Size, "array index out of range");
  return value._storage[Index];
}

template <std::size_t Index, typename T, std::size_t Size>
constexpr const T &get(const array<T, Size> &value) noexcept {
  static_assert(Index < Size, "array index out of range");
  return value._storage[Index];
}

template <std::size_t Index, typename T, std::size_t Size>
constexpr T &&get(array<T, Size> &&value) noexcept {
  static_assert(Index < Size, "array index out of range");
  return std::move(value._storage[Index]);
}

template <std::size_t Index, typename T, std::size_t Size>
constexpr const T &&get(const array<T, Size> &&value) noexcept {
  static_assert(Index < Size, "array index out of range");
  return std::move(value._storage[Index]);
}

} // namespace compat
} // namespace omni

// Match the standard tuple protocol without adding std::get overloads.
#  if defined(__clang__) && __clang_major__ < 7 && defined(_GLIBCXX_RELEASE) \
    && _GLIBCXX_RELEASE <= 7
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wmismatched-tags"
#  endif

namespace std {

template <typename T, size_t Size>
struct tuple_size<omni::compat::array<T, Size>>:
    integral_constant<size_t, Size> {};

template <size_t Index, typename T, size_t Size>
struct tuple_element<Index, omni::compat::array<T, Size>> {
  static_assert(Index < Size, "array index out of range");
  using type = T;
};

} // namespace std

#  if defined(__clang__) && __clang_major__ < 7 && defined(_GLIBCXX_RELEASE) \
    && _GLIBCXX_RELEASE <= 7
#    pragma clang diagnostic pop
#  endif
#endif
