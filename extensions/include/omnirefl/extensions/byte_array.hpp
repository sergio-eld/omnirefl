#pragma once

#include <omnirefl/extensions/compat.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>
#include <vector>

#if defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
#  include <span>
#else
#  include <tcb/span.hpp>
#endif

namespace omni {
namespace compat {

#if defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
using std::as_bytes;
using std::byte;
using std::span;
#else
// FIXME: [high] TCB implements as_bytes with reinterpret_cast. Indexing
// across the resulting view relies on object representation access that
// older C++ wording does not guarantee (WG21 P1839).
using tcb::as_bytes;
using tcb::byte;
using tcb::span;
#endif

} // namespace compat

namespace traits {

/** A sized contiguous range of uint8_t or std::byte. */
template <typename T, typename = void>
struct is_byte_array: std::false_type {};

template <typename T>
struct is_byte_array<T,
  compat::void_t<
    compat::enable_if_t<
      std::is_same<compat::range_value_t<T>, std::uint8_t>::value
#if defined(__cpp_lib_byte) && __cpp_lib_byte >= 201603L
      || std::is_same<compat::range_value_t<T>, std::byte>::value
#endif
      >,
    decltype(std::declval<const T &>().data()),
    decltype(std::declval<const T &>().size())>>:
    compat::bool_constant<
#if defined(__cpp_lib_ranges) && __cpp_lib_ranges >= 201911L
      std::ranges::contiguous_range<const T> &&
#endif
      std::is_convertible<decltype(std::declval<const T &>().data()),
        const compat::range_value_t<T> *>::value> {
};

#if defined(__cpp_concepts) && 201907L <= __cpp_concepts
template <typename T>
concept byte_array_like = is_byte_array<T>::value;
#endif

} // namespace traits

namespace adapt {

// REFACTORME: [medium] Separate fixed-size length checks from resizing.
// A vector always reports success unless resize throws. An array can only
// report whether its existing size matches the incoming length.
// Decode only into owning storage. A span would borrow the input or
// overwrite caller-owned memory while constructing a fresh record.
template <typename Byte, typename Allocator>
bool try_resize_buffer(std::vector<Byte, Allocator> *value, std::size_t size) {
  value->resize(size);
  return true;
}

template <typename Byte, std::size_t N>
bool try_resize_buffer(std::array<Byte, N> *, std::size_t size) {
  return size == N;
}

} // namespace adapt
} // namespace omni
