#pragma once

#include <omnirefl/compat.hpp>
#include <omnirefl/traits.hpp>

#if defined(__has_include)
#  if __has_include(<version>)
#    include <version>
#  endif
#  if 201703L <= OMNI_CPLUSPLUS && __has_include(<variant>)
#    include <variant>
#  endif
#  if 201703L <= OMNI_CPLUSPLUS && __has_include(<string_view>)
#    include <string_view>
#  endif
#endif

#if defined(OMNI_TOOL_RUN)
// Only the fallbacks selected here get automatic metadata exclusions.
#  include <omnirefl/reflected_scope.hpp>
#endif

// FIXME: [high] [external] Remove string_view_lite-compare.patch after upstream
// fixes signed-char ordering in its comparison fallback. Fetched copies are
// patched so UTF-8/high-byte strings use the same ordering as std::string_view.

#if defined(__cpp_lib_string_view) && 201606L <= __cpp_lib_string_view
#  include <string_view>
#else
#  include <nonstd/string_view.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(nonstd::string_view);
#  endif
#endif

namespace omni {
namespace compat {

#if defined(__cpp_lib_string_view) && 201606L <= __cpp_lib_string_view
using std::basic_string_view;
using std::string_view;
#else
using nonstd::basic_string_view;
using nonstd::string_view;
#endif

} // namespace compat
} // namespace omni

// FIXME: [medium] [external] Remove tl_optional-constexpr.patch when upstream
// preserves C++11 constexpr constructors for trivially destructible storage.
// Its TL_OPTIONAL_11_CONSTEXPR guard also disables constructors, although
// C++11's implicit const applies only to member functions. Fetched copies
// are patched; caller-provided tl::optional packages remain unchanged.

#if defined(__cpp_lib_optional) && 201606L <= __cpp_lib_optional
#  include <optional>
#else
#  include <tl/optional.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tl::optional<int>, tl::nullopt_t);
#  endif
#endif

namespace omni {
namespace compat {

#if defined(__cpp_lib_optional) && 201606L <= __cpp_lib_optional
using std::optional;
using std::nullopt;
using std::nullopt_t;
using std::make_optional;
#else
using tl::optional;
using tl::nullopt;
using tl::nullopt_t;
using tl::make_optional;
#endif

} // namespace compat
} // namespace omni

#if defined(__cpp_lib_variant)
#  include <variant>
#else
#  include <mpark/variant.hpp>
#  if defined(OMNI_TOOL_RUN)
// The variant protocol already skips the wrapper and discovers alternatives.
OMNI_SKIP_METADATA(mpark::monostate);
#  endif
#endif

#if defined(MPARK_VARIANT_HPP)
// Qualified specializations follow the selected std or Omni declarations.
template <typename... Alternative>
struct omni::variant_size<mpark::variant<Alternative...>>:
    std::integral_constant<std::size_t, sizeof...(Alternative)> {};

template <std::size_t Index, typename... Alternative>
struct omni::variant_alternative<Index, mpark::variant<Alternative...>>:
    std::tuple_element<Index, std::tuple<Alternative...>> {};
#endif

namespace omni {
namespace compat {

#if defined(__cpp_lib_variant)
using std::variant;
using std::monostate;
using std::visit;
using std::get_if;
using std::holds_alternative;
#else
using mpark::variant;
using mpark::monostate;
using mpark::visit;
using mpark::get_if;
using mpark::holds_alternative;
#endif

} // namespace compat
} // namespace omni

// The extensions use expected's monadic operations, not just value storage.
#if defined(__cpp_lib_expected) && 202211L <= __cpp_lib_expected
#  include <expected>
#else
#  include <tl/expected.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tl::expected<int, int>, tl::unexpected<int>);
#  endif
#endif

namespace omni {
namespace compat {

#if defined(__cpp_lib_expected) && 202211L <= __cpp_lib_expected
using std::expected;
using std::unexpected;
#else
using tl::expected;
using tl::unexpected;
#endif

} // namespace compat
} // namespace omni

#if defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
#  include <span>
#else
#  include <tcb/span.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tcb::span<int>);
#  endif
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
} // namespace omni
