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

#if defined(__cpp_lib_string_view) && 201606L <= __cpp_lib_string_view
#  include <string_view>

namespace omni {
namespace compat {

using std::basic_string_view;
using std::string_view;

} // namespace compat
} // namespace omni
#else
#  include <nonstd/string_view.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(nonstd::string_view);
#  endif

namespace omni {
namespace compat {

using nonstd::basic_string_view;
using nonstd::string_view;

} // namespace compat
} // namespace omni
#endif

#if defined(__cpp_lib_optional) && 201606L <= __cpp_lib_optional
#  include <optional>

namespace omni {
namespace compat {

using std::optional;
using std::nullopt;
using std::nullopt_t;
using std::make_optional;

} // namespace compat
} // namespace omni
#else
#  include <tl/optional.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tl::optional<int>, tl::nullopt_t);
#  endif

namespace omni {
namespace compat {

using tl::optional;
using tl::nullopt;
using tl::nullopt_t;
using tl::make_optional;

} // namespace compat
} // namespace omni
#endif

#if defined(__cpp_lib_variant)
#  include <variant>

namespace omni {
namespace compat {

using std::variant;
using std::monostate;
using std::visit;
using std::get_if;
using std::holds_alternative;

} // namespace compat
} // namespace omni
#else
#  include <mpark/variant.hpp>
#  if defined(OMNI_TOOL_RUN)
// The variant protocol already skips the wrapper and discovers alternatives.
OMNI_SKIP_METADATA(mpark::monostate);
#  endif

namespace omni {
namespace compat {

using mpark::variant;
using mpark::monostate;
using mpark::visit;
using mpark::get_if;
using mpark::holds_alternative;

} // namespace compat
} // namespace omni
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

// The extensions use expected's monadic operations, not just value storage.
#if defined(__cpp_lib_expected) && 202211L <= __cpp_lib_expected
#  include <expected>

namespace omni {
namespace compat {

using std::optional;
using std::nullopt;
using std::nullopt_t;
using std::make_optional;

} // namespace compat
} // namespace omni
#else
#  include <tl/optional.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tl::optional<int>, tl::nullopt_t);
#  endif

namespace omni {
namespace compat {

using tl::optional;
using tl::nullopt;
using tl::nullopt_t;
using tl::make_optional;

} // namespace compat
} // namespace omni
#endif

#if defined(__cpp_lib_variant)
#  include <variant>

namespace omni {
namespace compat {

using std::variant;
using std::monostate;
using std::visit;
using std::get_if;
using std::holds_alternative;

} // namespace compat
} // namespace omni
#else
#  include <mpark/variant.hpp>
#  if defined(OMNI_TOOL_RUN)
// The variant protocol already skips the wrapper and discovers alternatives.
OMNI_SKIP_METADATA(mpark::monostate);
#  endif

namespace omni {
namespace compat {

using mpark::variant;
using mpark::monostate;
using mpark::visit;
using mpark::get_if;
using mpark::holds_alternative;

} // namespace compat
} // namespace omni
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

// The extensions use expected's monadic operations, not just value storage.
#if defined(__cpp_lib_expected) && 202211L <= __cpp_lib_expected
#  include <expected>

namespace omni {
namespace compat {

using std::expected;
using std::unexpected;

} // namespace compat
} // namespace omni
#else
#  include <tl/expected.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tl::expected<int, int>, tl::unexpected<int>);
#  endif

namespace omni {
namespace compat {

using tl::expected;
using tl::unexpected;

} // namespace compat
} // namespace omni
#endif

#if defined(__cpp_lib_span) && __cpp_lib_span >= 202002L
#  include <span>

namespace omni {
namespace compat {

using std::as_bytes;
using std::byte;
using std::span;

} // namespace compat
} // namespace omni
#else
#  include <tcb/span.hpp>
#  if defined(OMNI_TOOL_RUN)
OMNI_SKIP_METADATA(tcb::span<int>);
#  endif

namespace omni {
namespace compat {

// FIXME: [high] TCB implements as_bytes with reinterpret_cast. Indexing
// across the resulting view relies on object representation access that
// older C++ wording does not guarantee (WG21 P1839).
using tcb::as_bytes;
using tcb::byte;
using tcb::span;

} // namespace compat
} // namespace omni
#endif
