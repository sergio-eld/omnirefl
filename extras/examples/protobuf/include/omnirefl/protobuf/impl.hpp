#pragma once

#include <omnirefl/extensions/expect.hpp>
#include <omnirefl/extensions/static_string.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/functional.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace omni {
namespace protobuf {
namespace detail {

constexpr unsigned nesting_limit = 64;

inline bool native_little_endian() {
  const std::uint16_t value = 1;
  return *reinterpret_cast<const unsigned char *>(&value) == 1;
}

// C++11 constant evaluation needs expression-only recursion (at most 10 bytes).
constexpr std::size_t varint_size(std::uint64_t value) {
  return value < 128 ? 1 : 1 + varint_size(value >> 7);
}

constexpr std::size_t delimited_size(unsigned number, std::size_t payload) {
  return varint_size((static_cast<std::uint64_t>(number) << 3) | 2)
    + varint_size(payload) + payload;
}

inline std::size_t growing_capacity(std::size_t current,
  std::size_t needed,
  std::size_t maximum) {
  auto capacity = std::max(current, std::size_t{1});
  while (capacity < needed && capacity <= maximum / 2)
    capacity *= 2;
  return std::max(needed, capacity);
}

// Primitive parsing shares cursor/error state; public operations return
// expected. Bounded views avoid owning unknown fields or nested payloads.
struct reader {
  compat::span<const compat::byte> bytes;
  std::size_t position;
  unsigned depth;
  std::string error;

  bool fail(std::string message) {
    if (this->error.empty())
      this->error = std::move(message);
    return false;
  }

  bool varint(std::uint64_t *value) {
    *value = 0;
    for (unsigned shift = 0; shift < 70; shift += 7) {
      if (this->position == this->bytes.size())
        return this->fail("truncated varint");
      const auto byte =
        static_cast<unsigned char>(this->bytes[this->position++]);
      if (63 == shift && 1 < byte)
        return this->fail("varint overflow");
      *value |= static_cast<std::uint64_t>(byte & 0x7f) << shift;
      if (!(byte & 0x80))
        return true;
    }
    return this->fail("varint overflow");
  }

  bool block(reader *child) {
    std::uint64_t length = 0;
    if (!this->varint(&length))
      return false;
    if (length > this->bytes.size() - this->position)
      return this->fail("truncated length-delimited field");
    *child = {
      /*bytes=*/this->bytes.subspan(this->position,
        static_cast<std::size_t>(length)),
      /*position=*/0,
      /*depth=*/this->depth,
      /*error=*/{},
    };
    this->position += static_cast<std::size_t>(length);
    return true;
  }

  bool skip(unsigned wire) {
    std::uint64_t ignored = 0;
    reader child{};
    if (0 == wire)
      return this->varint(&ignored);
    if (2 == wire)
      return this->block(&child);
    const std::size_t width = 1 == wire ? 8 : 5 == wire ? 4 : 0;
    if (!width)
      return this->fail("unsupported protobuf wire type");
    if (width > this->bytes.size() - this->position)
      return this->fail("truncated fixed-width field");
    this->position += width;
    return true;
  }
};

inline void append_bytes(std::vector<std::uint8_t> *bytes,
  const void *data,
  std::size_t size) {
  if (size) {
    const auto *first = static_cast<const unsigned char *>(data);
    bytes->insert(bytes->end(), first, first + size);
  }
}

inline void varint(std::vector<std::uint8_t> *bytes, std::uint64_t value) {
  while (value >= 128) {
    bytes->push_back(static_cast<std::uint8_t>(value | 0x80));
    value >>= 7;
  }
  bytes->push_back(static_cast<std::uint8_t>(value));
}

inline void
  key(std::vector<std::uint8_t> *bytes, unsigned number, unsigned wire) {
  varint(bytes, (static_cast<std::uint64_t>(number) << 3) | wire);
}

inline std::size_t begin_message(std::vector<std::uint8_t> *bytes,
  unsigned number) {
  key(bytes, number, 2);
  const auto prefix = bytes->size();
  bytes->push_back(0);
  return prefix;
}

inline void finish_message(std::vector<std::uint8_t> *bytes,
  std::size_t prefix) {
  // Patch the length after writing directly into the final buffer. Small
  // messages need one byte; larger prefixes shift only this message's body.
  const auto size = bytes->size() - prefix - 1;
  if (size >= 128)
    bytes->insert(bytes->begin() + prefix, varint_size(size) - 1, 0);
  auto length = size;
  do {
    (*bytes)[prefix++] =
      static_cast<std::uint8_t>((length & 0x7f) | (length >= 128 ? 0x80 : 0));
    length >>= 7;
  } while (length);
}

// Wire framing is metadata-independent; interpretation below requires scope.
} // namespace detail

namespace reflected_scope {
namespace detail {

using omni::protobuf::detail::append_bytes;
using omni::protobuf::detail::key;
using omni::protobuf::detail::begin_message;
using omni::protobuf::detail::finish_message;
using omni::protobuf::detail::nesting_limit;
using omni::protobuf::detail::native_little_endian;
using omni::protobuf::detail::reader;
using omni::protobuf::detail::varint;
using omni::protobuf::detail::varint_size;
using omni::protobuf::detail::delimited_size;
using omni::protobuf::detail::growing_capacity;

struct field_names {
  template <typename... Meta>
  constexpr auto operator()(
    omni::type_t<std::tuple<omni::data_member_meta_t<Meta>...>>) const
    -> std::array<compat::string_view, sizeof...(Meta)> {
    return {{compat::string_view{omni::data_member_meta_t<Meta>::name()}...}};
  }
};

OMNI_CONSTRAINED_TEMPLATE((typename Field),
  (omni::traits::is<omni::data_member_meta_t, Field>()
    || omni::traits::is<omni::data_member_binding_t, Field>()))
struct field_name_text {
  static constexpr auto str() -> decltype(Field::name()) {
    return Field::name();
  }
  static constexpr compat::string_view view() {
    return omni::detail::static_text_view::of<field_name_text>();
  }
};

// Type-only selection avoids indexed tuple access and tuple constructors.
template <typename Predicate, typename Selected, typename... Element>
struct select_member_types;

template <typename Predicate, typename... Selected>
struct select_member_types<Predicate, std::tuple<Selected...>> {
  using type = std::tuple<Selected...>;
};

template <typename Predicate,
  typename... Selected,
  typename Element,
  typename... Rest>
struct select_member_types<Predicate,
  std::tuple<Selected...>,
  Element,
  Rest...>:
    select_member_types<Predicate,
      compat::conditional_t<
        omni::fn::detail::filter_constant<Predicate, Element &&>::value,
        std::tuple<Selected..., Element>,
        std::tuple<Selected...>>,
      Rest...> {};

template <typename Predicate, typename Tuple>
struct selected_member_types;

template <typename Predicate, typename... Element>
struct selected_member_types<Predicate, std::tuple<Element...>>:
    select_member_types<compat::decay_t<Predicate>, std::tuple<>, Element...> {
  static_assert(
    omni::fn::detail::is_type_callable<compat::decay_t<Predicate>>::value,
    "filter predicates must encode selection in their type");
  static_assert(
    std::is_default_constructible<compat::decay_t<Predicate>>::value,
    "filter predicates must be default constructible");
};

template <typename Record, typename Tuple>
struct member_binding_types;

template <typename Record, typename... Meta>
struct member_binding_types<Record,
  std::tuple<omni::data_member_meta_t<Meta>...>> {
  using type = std::tuple<omni::data_member_binding_t<Record, Meta>...>;
};

template <typename Record, typename Predicate>
using selected_bindings_t = typename selected_member_types<Predicate,
  typename member_binding_types<Record,
    typename omni::meta_for<Record>::accessible_data_members_t>::type>::type;

// GCC 7 cannot expand a pack referenced only inside a lambda body. This
// named continuation keeps the field type in the enclosing pack expansion.
OMNI_CONSTRAINED_TEMPLATE((typename Visit, typename Result, typename Field),
  (omni::traits::is<omni::data_member_meta_t, Field>()
    || omni::traits::is<omni::data_member_binding_t, Field>()))
struct member_step {
  const Visit &visit;
  Field field;

  Result operator()(typename Result::value_type &&value) const {
    return this->visit(std::move(value), this->field);
  }
};

// C++11 braced-list evaluation preserves field order. The expected result is
// also the stop state; and_then skips visitors after a failed field.
template <typename Visit, typename Result, typename Record, typename... Meta>
Result try_fold_members(const Visit &visit,
  Result result,
  Record *record,
  // Deduce Record only from the pointer. MSVC 19.43 otherwise fails to
  // match an empty binding pack when all selected fields are read-only.
  omni::type_t<std::tuple<omni::data_member_binding_t<
    typename compat::type_identity<Record>::type, Meta>...>>) {
  static_cast<void>(std::initializer_list<int>{(
    result = std::move(result).and_then(
      member_step<Visit, Result, omni::data_member_binding_t<Record, Meta>>{
        visit,
        omni::data_member_binding_t<Record, Meta>{*record}}),
    0)...});
  return result;
}

template <typename Visit, typename Result, typename Record, typename... Meta>
Result fold_members(const Visit &visit,
  Result result,
  const Record *record,
  omni::type_t<
    std::tuple<omni::data_member_binding_t<const Record, Meta>...>>) {
  static_cast<void>(std::initializer_list<int>{(
    result = visit(std::move(result),
      omni::data_member_binding_t<const Record, Meta>{*record}),
    0)...});
  return result;
}

template <typename Visit, typename Result, typename... Meta>
Result try_fold_members(const Visit &visit,
  Result result,
  omni::type_t<std::tuple<omni::data_member_meta_t<Meta>...>>) {
  static_cast<void>(std::initializer_list<int>{(
    result = std::move(result).and_then(
      member_step<Visit, Result, omni::data_member_meta_t<Meta>>{visit,
        omni::data_member_meta_t<Meta>{}}),
    0)...});
  return result;
}

// A filtered view retains the original positions used for default numbers.
template <typename Record, std::size_t Size>
struct message_layout {
  std::array<unsigned, Size> numbers;

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_meta_t, Field>()
      || omni::traits::is<omni::data_member_binding_t, Field>()))
  unsigned number() const {
    // Only the field's position is constant; configured numbers stay per call.
    // C++11 libc++ cannot constexpr-construct the filtered std::tuple.
    using fields_t = typename selected_member_types<
      decltype(omni::fn::is_non_static && omni::fn::is_non_functional),
      typename omni::meta_for<Record>::accessible_data_members_t>::type;
    constexpr auto index = position<Field>(omni::type_t<fields_t>{});
    static_assert(index < Size, "field must belong to the message layout");
    return this->numbers[index];
  }

  private:
  // C++11 needs recursion, a typed string provider, and raw array access:
  // std::array element access is constexpr only from C++14.
  OMNI_CONSTRAINED_TEMPLATE((typename Field, typename... Meta),
    (omni::traits::is<omni::data_member_meta_t, Field>()
      || omni::traits::is<omni::data_member_binding_t, Field>()))
  static constexpr std::size_t position(
    omni::type_t<std::tuple<omni::data_member_meta_t<Meta>...>>) {
    return position<Field>(
      {compat::string_view{omni::data_member_meta_t<Meta>::name()}..., {}},
      0);
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_meta_t, Field>()
      || omni::traits::is<omni::data_member_binding_t, Field>()))
  static constexpr std::size_t
    position(const compat::string_view (&names)[Size + 1], std::size_t index) {
    return index == Size
        || cpp11_static_string<field_name_text<Field>>::equals(names[index])
      ? index : position<Field>(names, index + 1);
  }
};

struct number_entry {
  compat::string_view name;
  std::uint64_t number;
};

struct number_entries {
  template <typename... Entries>
  auto operator()(const Entries &...entries) const
    -> std::array<number_entry, sizeof...(Entries)> {
    static_assert(
      compat::conjunction<std::is_integral<
        compat::remove_cvref_t<decltype(std::get<1>(entries))>>...>::value,
      "Protobuf field numbers must be integral");
    return {{{compat::string_view{std::get<0>(entries)},
      static_cast<std::uint64_t>(std::get<1>(entries))}...}};
  }
};

template <typename Record, typename Policy>
auto prepare_layout(const Policy &policy) -> compat::expected<
  message_layout<Record,
    std::tuple_size<typename selected_member_types<
      decltype(omni::fn::is_non_static && omni::fn::is_non_functional),
      typename omni::meta_for<
        Record>::accessible_data_members_t>::type>::value>,
  std::string> {
  static_assert(is_message_policy<Policy>::value,
    "select_policy must return protobuf::message_policy_t");
  using fields_t = typename selected_member_types<
    decltype(omni::fn::is_non_static && omni::fn::is_non_functional),
    typename omni::meta_for<Record>::accessible_data_members_t>::type;
  constexpr auto names = field_names{}(omni::type_t<fields_t>{});
  message_layout<Record, std::tuple_size<fields_t>::value> layout{{}};
  for (std::size_t index = 0; index < names.size(); ++index)
    layout.numbers[index] = static_cast<unsigned>(index + 1);

  if (!mapping::valid_record_policy(names, policy.record))
    return compat::unexpected<std::string>{"invalid record policy names"};

  const auto entries = compat::apply(number_entries{}, policy.field_numbers);
  for (std::size_t index = 0; index < entries.size(); ++index) {
    const auto &entry = entries[index];
    const auto found = std::find(names.begin(), names.end(), entry.name);
    if (found == names.end())
      return compat::unexpected<std::string>{"unknown protobuf field name"};
    if (!entry.number || 0x1fffffff < entry.number
      || (19000 <= entry.number && 19999 >= entry.number))
      return compat::unexpected<std::string>{"invalid protobuf field number"};
    for (std::size_t previous = 0; previous < index; ++previous)
      if (entries[previous].name == entry.name)
        return compat::unexpected<std::string>{"duplicate protobuf field name"};
    layout.numbers[static_cast<std::size_t>(found - names.begin())] =
      static_cast<unsigned>(entry.number);
  }
  for (std::size_t index = 0; index < names.size(); ++index) {
    const auto number = layout.numbers[index];
    if (!number || 0x1fffffff < number || (19000 <= number && 19999 >= number))
      return compat::unexpected<std::string>{"invalid protobuf field number"};
    for (std::size_t previous = 0; previous < index; ++previous)
      if (layout.numbers[previous] == number)
        return compat::unexpected<std::string>{
          "duplicate protobuf field number"};
  }
  return layout;
}

// A repeated/map/optional field must have an ordinary protobuf value inside;
// nested cardinalities require an explicit wrapper message.
template <typename Value>
struct ordinary_value:
    compat::bool_constant<std::is_arithmetic<Value>::value
      || std::is_enum<Value>::value || std::is_same<std::string, Value>::value
      || traits::is_byte_array<Value>::value
      || omni::is_reflected_record<Value>::value> {};

template <typename Value, typename Allocator>
struct ordinary_value<std::vector<Value, Allocator>>:
    traits::is_byte_array<std::vector<Value, Allocator>> {};

template <typename Key, typename Value, typename Compare, typename Allocator>
struct ordinary_value<std::map<Key, Value, Compare, Allocator>>:
    std::false_type {};

template <typename Value>
struct ordinary_value<compat::optional<Value>>: std::false_type {};

template <typename Value, typename = void>
struct representation {
  static std::string error() {
    return ordinary_value<Value>::value
        && (!std::is_floating_point<Value>::value || sizeof(Value) == 4
          || sizeof(Value) == 8)
      ? std::string{}
      : "unsupported protobuf field type";
  }
};

template <typename Value>
struct representation<Value, compat::enable_if_t<std::is_enum<Value>::value>> {
  static std::string error() {
    if (!omni::meta_for<Value>::has_fixed_underlying_type())
      return std::string{omni::meta_for<Value>::qualified_type_name()}
      + ": protobuf requires a fixed enum underlying type";
    constexpr auto entries = omni::meta_for<Value>::enumerators();
    for (const auto &entry : entries) {
      const bool outside =
        std::is_signed<typename std::underlying_type<Value>::type>::value
        ? (static_cast<std::int64_t>(entry.first)
              < std::numeric_limits<std::int32_t>::min()
            || static_cast<std::int64_t>(entry.first)
              > std::numeric_limits<std::int32_t>::max())
        : static_cast<std::uint64_t>(entry.first) > static_cast<std::uint64_t>(
            std::numeric_limits<std::int32_t>::max());
      if (outside)
        return "protobuf enum values must fit int32";
    }
    return {};
  }
};

template <typename Value, typename Allocator>
struct representation<std::vector<Value, Allocator>,
  compat::enable_if_t<
    !traits::is_byte_array<std::vector<Value, Allocator>>::value>> {
  static std::string error() {
    return ordinary_value<Value>::value
      ? representation<Value>::error()
      : "nested protobuf repetition requires a wrapper message";
  }
};

template <typename Key, typename Value, typename Compare, typename Allocator>
struct representation<std::map<Key, Value, Compare, Allocator>> {
  static std::string error() {
    if (!(std::is_integral<Key>::value
          || std::is_same<std::string, Key>::value))
      return "unsupported protobuf map key type";
    return ordinary_value<Value>::value
      ? representation<Value>::error()
      : "protobuf map values require an ordinary value or wrapper message";
  }
};

template <typename Value>
struct representation<compat::optional<Value>> {
  static std::string error() {
    return ordinary_value<Value>::value
      ? representation<Value>::error()
      : "optional protobuf collections require a wrapper message";
  }
};

struct check_field_type {
  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_meta_t, Field>()
      || omni::traits::is<omni::data_member_binding_t, Field>()))
  auto operator()(compat::monostate, Field field) const
    -> compat::expected<compat::monostate, std::string> {
    const auto error =
      representation<compat::remove_cv_t<typename Field::type>>::error();
    if (!error.empty())
      return compat::unexpected<std::string>{std::string{field.name()} + " ("
        + field.spelled_qualified_type_name() + "): " + error};
    return compat::monostate{};
  }
};

// Exact sizes reserve directly; lower bounds retain geometric buffer growth.
struct size_estimate {
  std::size_t bytes;
  bool exact;
};

template <typename Value>
struct record_codec;

template <typename Value>
struct unsupported_codec {
  // Unsupported representations are rejected by the encoder, not size hints.
  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned) {
    return 0;
  }

  template <typename Selector>
  static size_estimate
    estimate_size(const Selector &, unsigned, const Value &, unsigned) {
    return {0, false};
  }

  static constexpr unsigned wire = 2;

  template <typename Selector>
  static auto write(const Selector &,
    std::vector<std::uint8_t> *,
    unsigned,
    const Value &,
    unsigned) -> compat::expected<compat::monostate, std::string> {
    return compat::unexpected<std::string>{"unsupported protobuf field type"};
  }

  template <typename Selector>
  static bool read(const Selector &, reader *input, unsigned, Value *) {
    return input->fail("unsupported protobuf field type");
  }
};

// Explicit scalar/container specializations take precedence, even when a
// compatibility wrapper also has reflected record metadata.
template <typename Value, typename = void>
struct codec:
    compat::conditional_t<omni::is_reflected_record<Value>::value,
      record_codec<Value>,
      unsupported_codec<Value>> {};

template <typename Value>
struct codec<Value,
  compat::enable_if_t<
    compat::disjunction<std::is_integral<Value>, std::is_enum<Value>>::value>> {
  static constexpr unsigned wire = 0;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned number) {
    return varint_size(static_cast<std::uint64_t>(number) << 3) + 1;
  }

  template <typename Selector>
  static size_estimate estimate_size(const Selector &,
    unsigned number,
    const Value &value,
    unsigned) {
    return {varint_size(static_cast<std::uint64_t>(number) << 3)
        + varint_size(static_cast<std::uint64_t>(value)),
      true};
  }

  static void write_value(std::vector<std::uint8_t> *bytes, Value value) {
    varint(bytes, static_cast<std::uint64_t>(value));
  }

  template <typename Selector>
  static auto write(const Selector &,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    Value value,
    unsigned) -> compat::expected<compat::monostate, std::string> {
    key(bytes, number, wire);
    write_value(bytes, value);
    return compat::monostate{};
  }

  template <typename Selector>
  static bool
    read(const Selector &, reader *input, unsigned actual_wire, Value *value) {
    std::uint64_t raw = 0;
    if (wire != actual_wire)
      return input->fail("integer has an incompatible wire type");
    if (!input->varint(&raw))
      return false;
    // int32/int64 use two's-complement varints, not zig-zag encoding.
    // TODO: [medium] Validate narrower C++ integer destinations.
    *value = static_cast<Value>(raw);
    return true;
  }
};

template <typename Value>
struct codec<Value,
  compat::enable_if_t<std::is_floating_point<Value>::value
    && (sizeof(Value) == 4 || sizeof(Value) == 8)>> {
  static constexpr unsigned wire = 4 == sizeof(Value) ? 5 : 1;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned number) {
    return varint_size(static_cast<std::uint64_t>(number) << 3) + sizeof(Value);
  }

  template <typename Selector>
  static size_estimate
    estimate_size(const Selector &, unsigned number, const Value &, unsigned) {
    return {minimum_size<Selector>(number), true};
  }

  static void write_value(std::vector<std::uint8_t> *bytes, Value value) {
    static_assert(4 == sizeof(Value) || 8 == sizeof(Value),
      "Protobuf supports float and double");
    static_assert(std::numeric_limits<Value>::is_iec559,
      "Protobuf floating-point fields require IEEE 754");
    using bits =
      compat::conditional_t<4 == sizeof(Value), std::uint32_t, std::uint64_t>;
    bits raw = 0;
    std::memcpy(&raw, &value, sizeof(Value));
    for (unsigned shift = 0; shift < 8 * sizeof(Value); shift += 8)
      bytes->push_back(static_cast<std::uint8_t>(raw >> shift));
  }

  template <typename Selector>
  static auto write(const Selector &,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    Value value,
    unsigned) -> compat::expected<compat::monostate, std::string> {
    key(bytes, number, wire);
    write_value(bytes, value);
    return compat::monostate{};
  }

  template <typename Selector>
  static bool
    read(const Selector &, reader *input, unsigned actual_wire, Value *value) {
    if (wire != actual_wire
      || sizeof(Value) > input->bytes.size() - input->position)
      return input->fail("invalid fixed-width number");
    using bits =
      compat::conditional_t<4 == sizeof(Value), std::uint32_t, std::uint64_t>;
    bits raw = 0;
    for (unsigned shift = 0; shift < 8 * sizeof(Value); shift += 8)
      raw |= static_cast<bits>(
               static_cast<unsigned char>(input->bytes[input->position++]))
        << shift;
    std::memcpy(value, &raw, sizeof(Value));
    return true;
  }
};

template <typename Value>
struct codec<Value,
  compat::enable_if_t<std::is_same<Value, std::string>::value
    || traits::is_byte_array<Value>::value>> {
  static constexpr unsigned wire = 2;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned number) {
    return delimited_size(number, 0);
  }

  template <typename Selector>
  static size_estimate estimate_size(const Selector &,
    unsigned number,
    const Value &value,
    unsigned) {
    return {delimited_size(number, value.size()), true};
  }

  template <typename Selector>
  static auto write(const Selector &,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const Value &value,
    unsigned) -> compat::expected<compat::monostate, std::string> {
    key(bytes, number, wire);
    varint(bytes, value.size());
    append_bytes(bytes, value.data(), value.size());
    return compat::monostate{};
  }

  template <typename Selector>
  static bool
    read(const Selector &, reader *input, unsigned actual_wire, Value *value) {
    reader text{};
    if (wire != actual_wire)
      return input->fail("expected a length-delimited field");
    if (!input->block(&text))
      return false;
    return assign(input, value, text.bytes);
  }

  static bool assign(reader *,
    std::string *value,
    compat::span<const compat::byte> text) {
    value->resize(text.size());
    if (text.size())
      std::memcpy(&(*value)[0], text.data(), text.size());
    return true;
  }

  // TODO: [medium] Avoid initializing vector elements that memcpy immediately
  // overwrites. Direct range assignment cut byte-field decode time by about
  // 18% in a local GCC benchmark. Find a portable way to copy from a byte
  // span into vector<uint8_t> without relying on a reinterpreted range.
  template <typename Bytes>
  static bool
    assign(reader *input, Bytes *value, compat::span<const compat::byte> text) {
    if (!adapt::try_resize_buffer(value, text.size()))
      return input->fail("Protobuf bytes length " + std::to_string(text.size())
        + " does not match array size " + std::to_string(value->size()));
    if (text.size())
      std::memcpy(value->data(), text.data(), text.size());
    return true;
  }
};

template <typename Value, typename Allocator>
struct codec<std::vector<Value, Allocator>,
  compat::enable_if_t<
    !traits::is_byte_array<std::vector<Value, Allocator>>::value>> {
  static constexpr unsigned wire = 2;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned) {
    return 0;
  }

  template <typename Selector>
  static size_estimate estimate_size(const Selector &,
    unsigned number,
    const std::vector<Value, Allocator> &value,
    unsigned) {
    if (value.empty())
      return {0, true};
    if (std::is_arithmetic<Value>::value || std::is_enum<Value>::value)
      return {
        delimited_size(number,
          value.size()
            * (std::is_floating_point<Value>::value ? sizeof(Value) : 1)),
        std::is_floating_point<Value>::value
          || std::is_same<Value, bool>::value};
    return {
      value.size() * codec<Value>::template minimum_size<Selector>(number),
      false};
  }

  template <typename Selector>
  static auto write(const Selector &selector,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const std::vector<Value, Allocator> &values,
    unsigned depth) -> compat::expected<compat::monostate, std::string> {
    return write_values(selector, bytes, number, values, depth);
  }

  template <typename Selector>
  static bool read(const Selector &selector,
    reader *input,
    unsigned actual_wire,
    std::vector<Value, Allocator> *values) {
    if (2 == actual_wire && 2 != codec<Value>::wire) {
      reader packed{};
      if (!input->block(&packed))
        return false;
      if (!read_packed(selector, &packed, values))
        return input->fail(std::move(packed.error));
      return true;
    }
    Value value{};
    if (!codec<Value>::read(selector, input, actual_wire, &value))
      return false;
    values->push_back(std::move(value));
    return true;
  }

  // Separate C++11 overloads keep contiguous access out of vector<bool>.
  OMNI_CONSTRAINED_TEMPLATE((typename Selector, typename Element),
    (std::is_floating_point<Element>::value && codec<Element>::wire != 2))
  static bool read_packed(const Selector &,
    reader *input,
    std::vector<Element, Allocator> *values) {
    const auto size = input->bytes.size();
    if (size % sizeof(Element))
      return input->fail("packed floating-point payload length "
        + std::to_string(size) + " is not divisible by "
        + std::to_string(sizeof(Element)));
    const auto count = size / sizeof(Element);
    if (count > values->max_size() - values->size())
      return input->fail(
        "packed floating-point payload exceeds container size");
    const auto first = values->size();
    values->resize(first + count);
    if (size) {
      auto *destination =
        reinterpret_cast<unsigned char *>(values->data() + first);
      std::memcpy(destination, input->bytes.data(), size);
      // Protobuf uses little-endian IEEE 754, including on big-endian hosts.
      if (!native_little_endian())
        for (std::size_t offset = 0; offset != size; offset += sizeof(Element))
          std::reverse(destination + offset,
            destination + offset + sizeof(Element));
    }
    input->position = size;
    return true;
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Selector, typename Element),
    (!(std::is_floating_point<Element>::value && codec<Element>::wire != 2)))
  static bool read_packed(const Selector &selector,
    reader *input,
    std::vector<Element, Allocator> *values) {
    // Prefix length and static wire width give an allocation lower bound.
    // Varints occupy at most ten bytes; fixed-width counts are exact.
    const auto count = codec<Element>::wire == 0
      ? input->bytes.size() / 10 + (input->bytes.size() % 10 != 0)
      : input->bytes.size() / (codec<Element>::wire == 1 ? 8 : 4);
    const auto needed = values->size() + count;
    if (values->capacity() < needed)
      values->reserve(
        growing_capacity(values->capacity(), needed, values->max_size()));
    while (input->position < input->bytes.size()) {
      Element value{};
      if (!codec<Element>::read(selector, input, codec<Element>::wire, &value))
        return false;
      values->push_back(std::move(value));
    }
    return true;
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Selector, typename Element),
    (std::is_floating_point<Element>::value && codec<Element>::wire != 2))
  static auto write_values(const Selector &,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const std::vector<Element, Allocator> &values,
    unsigned) -> compat::expected<compat::monostate, std::string> {
    if (!values.empty()) {
      key(bytes, number, 2);
      varint(bytes, values.size() * sizeof(Element));
      if (native_little_endian())
        append_bytes(bytes, values.data(), values.size() * sizeof(Element));
      else
        for (const auto &value : values)
          codec<Element>::write_value(bytes, value);
    }
    return compat::monostate{};
  }

  // C++11 dispatch instantiates payload-only writes only for packable scalars.
  OMNI_CONSTRAINED_TEMPLATE((typename Selector, typename Element),
    ((std::is_integral<Element>::value || std::is_enum<Element>::value)
      && codec<Element>::wire != 2))
  static auto write_values(const Selector &,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const std::vector<Element, Allocator> &values,
    unsigned) -> compat::expected<compat::monostate, std::string> {
    if (!values.empty()) {
      const auto prefix = begin_message(bytes, number);
      for (const auto &value : values)
        codec<Element>::write_value(bytes, value);
      finish_message(bytes, prefix);
    }
    return compat::monostate{};
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Selector, typename Element),
    (!((std::is_arithmetic<Element>::value || std::is_enum<Element>::value)
      && codec<Element>::wire != 2)))
  static auto write_values(const Selector &selector,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const std::vector<Element, Allocator> &values,
    unsigned depth) -> compat::expected<compat::monostate, std::string> {
    for (const auto &value : values) {
      const auto result =
        codec<Element>::write(selector, bytes, number, value, depth);
      if (!result)
        return result;
    }
    return compat::monostate{};
  }
};

// Wire type is part of field identity. Numeric repetitions also accept packed
// input; other mismatches follow unknown-field handling instead of decoding.
template <typename Value>
bool accepts_wire(omni::type_t<Value>, unsigned wire) {
  return codec<Value>::wire == wire;
}

template <typename Value, typename Allocator>
auto accepts_wire(omni::type_t<std::vector<Value, Allocator>>, unsigned wire)
  -> compat::enable_if_t<
    !traits::is_byte_array<std::vector<Value, Allocator>>::value,
    bool> {
  return 2 == wire || codec<Value>::wire == wire;
}

template <typename Key, typename Value, typename Compare, typename Allocator>
struct codec<std::map<Key, Value, Compare, Allocator>> {
  static constexpr unsigned wire = 2;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned) {
    return 0;
  }

  template <typename Selector>
  static size_estimate estimate_size(const Selector &,
    unsigned number,
    const std::map<Key, Value, Compare, Allocator> &value,
    unsigned) {
    return value.empty()
      ? size_estimate{0, true}
      : size_estimate{value.size()
            * delimited_size(number,
              codec<Key>::template minimum_size<Selector>(1)
                + codec<Value>::template minimum_size<Selector>(2)),
          false};
  }

  template <typename Selector>
  static auto write(const Selector &selector,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const std::map<Key, Value, Compare, Allocator> &values,
    unsigned depth) -> compat::expected<compat::monostate, std::string> {
    if (!values.empty() && nesting_limit < depth)
      return compat::unexpected<std::string>{
        "message nesting exceeds 64 levels"};
    for (const auto &entry : values) {
      const auto prefix = begin_message(bytes, number);
      const auto key_result =
        codec<Key>::write(selector, bytes, 1, entry.first, depth + 1);
      if (!key_result)
        return key_result;
      const auto mapped =
        codec<Value>::write(selector, bytes, 2, entry.second, depth + 1);
      if (!mapped)
        return mapped;
      finish_message(bytes, prefix);
    }
    return compat::monostate{};
  }

  template <typename Selector>
  static bool read(const Selector &selector,
    reader *input,
    unsigned actual_wire,
    std::map<Key, Value, Compare, Allocator> *values) {
    reader entry{};
    if (wire != actual_wire)
      return input->fail("map has an incompatible wire type");
    if (!input->block(&entry))
      return false;
    entry.depth = input->depth + 1;
    if (nesting_limit < entry.depth)
      return input->fail("message nesting exceeds 64 levels");
    Key key_value{};
    Value value{};
    while (entry.position < entry.bytes.size()) {
      std::uint64_t tag = 0;
      if (!entry.varint(&tag) || !(tag >> 3) || (tag >> 3) > 0x1fffffff)
        return input->fail("invalid map field number");
      const bool valid = 1 == (tag >> 3)
          && accepts_wire(omni::type_t<Key>{}, tag & 7)
        ? codec<Key>::read(selector, &entry, tag & 7, &key_value)
        : 2 == (tag >> 3)
            && accepts_wire(omni::type_t<Value>{}, tag & 7)
        ? codec<Value>::read(selector, &entry, tag & 7, &value)
        : entry.skip(tag & 7);
      if (!valid)
        return input->fail(std::move(entry.error));
    }
    (*values)[std::move(key_value)] = std::move(value);
    return true;
  }
};

template <typename Value>
struct codec<compat::optional<Value>> {
  static constexpr unsigned wire = codec<Value>::wire;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned) {
    return 0;
  }

  template <typename Selector>
  static size_estimate estimate_size(const Selector &selector,
    unsigned number,
    const compat::optional<Value> &value,
    unsigned depth) {
    return value
      ? codec<Value>::estimate_size(selector, number, *value, depth)
      : size_estimate{0, true};
  }

  template <typename Selector>
  static auto write(const Selector &selector,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const compat::optional<Value> &value,
    unsigned depth) -> compat::expected<compat::monostate, std::string> {
    return value
      ? codec<Value>::write(selector, bytes, number, *value, depth)
      : compat::expected<compat::monostate, std::string>{compat::monostate{}};
  }

  template <typename Selector>
  static bool read(const Selector &selector,
    reader *input,
    unsigned actual_wire,
    compat::optional<Value> *value) {
    if (!*value)
      value->emplace();
    return codec<Value>::read(selector, input, actual_wire, &**value);
  }
};

// Raw arrays support C++11 constant evaluation; balanced summation keeps
// constexpr evaluation depth logarithmic for wide records.
template <std::size_t Size>
constexpr std::size_t sum_minimum_sizes(const std::size_t (&sizes)[Size],
  std::size_t first = 0,
  std::size_t last = Size) {
  return first == last ? 0
    : last - first == 1
    ? sizes[first]
    : sum_minimum_sizes(sizes, first, first + (last - first) / 2)
      + sum_minimum_sizes(sizes, first + (last - first) / 2, last);
}

template <typename Selector>
struct minimum_field_sizes {
  template <typename... Meta>
  constexpr std::size_t operator()(
    omni::type_t<std::tuple<omni::data_member_meta_t<Meta>...>>) const {
    return sum_minimum_sizes(
      {codec<compat::remove_cv_t<typename omni::data_member_meta_t<
         Meta>::type>>::template minimum_size<Selector>(1)...,
        std::size_t{0}});
  }
};

// Size hints visit schema fields, never range elements. Lengths and range
// sizes are O(1); range elements contribute their schema minimum.
template <typename Selector, typename Layout>
struct sum_field_sizes {
  const Selector &selector;
  const Layout &layout;
  unsigned depth;

  template <typename Record, typename Meta>
  size_estimate operator()(size_estimate size,
    omni::data_member_binding_t<Record, Meta> field) const {
    using value_type = compat::remove_cv_t<typename decltype(field)::type>;
    const auto member = codec<value_type>::estimate_size(this->selector,
      this->layout.template number<decltype(field)>(),
      field.value(),
      this->depth);
    return {size.bytes + member.bytes, size.exact && member.exact};
  }
};

// C++11's named visitors retain typed field bindings without generic lambdas.
template <typename Selector, typename Layout>
struct write_field {
  const Selector &selector;
  std::vector<std::uint8_t> *bytes;
  const Layout &layout;
  unsigned depth;

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_binding_t, Field>()))
  auto operator()(compat::monostate, Field field) const
    -> compat::expected<compat::monostate, std::string> {
    return codec<compat::remove_cv_t<typename Field::type>>::write(
      this->selector,
      this->bytes,
      this->layout.template number<Field>(),
      field.value(),
      this->depth);
  }
};

OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Meta),
  (!omni::data_member_meta_t<Meta>::is_bitfield()))
auto store_field(omni::data_member_binding_t<Record, Meta> field,
  typename omni::data_member_meta_t<Meta>::type &&value)
  -> compat::expected<compat::monostate, std::string> {
  field.set_value(std::move(value));
  return compat::monostate{};
}

// Only bit-fields narrow an identically typed value. Packed members need no
// equality operator, and moving their value before comparison loses its data.
OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Meta),
  (omni::data_member_meta_t<Meta>::is_bitfield()))
auto store_field(omni::data_member_binding_t<Record, Meta> field,
  typename omni::data_member_meta_t<Meta>::type &&value)
  -> compat::expected<compat::monostate, std::string> {
  field.set_value(value);
  if (field.value() != value) {
    const auto describe = [](typename omni::data_member_meta_t<Meta>::type v) {
      return v < static_cast<typename omni::data_member_meta_t<Meta>::type>(0)
        ? std::to_string(static_cast<std::int64_t>(v))
        : std::to_string(static_cast<std::uint64_t>(v));
    };
    return compat::unexpected<std::string>{
      std::string{omni::meta_for<Record>::qualified_type_name()} + "."
      + field.name() + ": value " + describe(value) + " is truncated to "
      + describe(field.value())};
  }
  return compat::monostate{};
}

template <typename Selector, typename Layout>
struct read_field {
  const Selector &selector;
  reader *input;
  const Layout &layout;
  unsigned number;
  unsigned wire;

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_binding_t, Field>()))
  auto operator()(bool found, Field field) const
    -> compat::expected<bool, std::string> {
    if (found || this->layout.template number<Field>() != this->number
      || !accepts_wire(omni::type_t<typename Field::type>{}, this->wire))
      return found;
    typename Field::type value = std::move(field).value();
    if (!codec<typename Field::type>::read(this->selector,
          this->input,
          this->wire,
          &value))
      return compat::unexpected<std::string>{std::move(this->input->error)};
    return store_field(field, std::move(value))
      .transform(omni::fn::constant(true));
  }
};

template <typename Value>
struct record_codec {
  static constexpr unsigned wire = 2;

  template <typename Selector>
  static constexpr std::size_t minimum_size(unsigned number) {
    return delimited_size(number, minimum_message<Selector>());
  }

  template <typename Selector>
  static size_estimate estimate_size(const Selector &selector,
    unsigned number,
    const Value &value,
    unsigned depth) {
    const auto body = estimate_message(selector, value, depth);
    return {delimited_size(number, body.bytes), body.exact};
  }

  // Policy filters are stateless type predicates. Nested field tags contribute
  // their one-byte minimum; configured larger IDs can only increase the hint.
  template <typename Selector>
  static constexpr std::size_t minimum_message() {
    using policy_t = decltype(compat::invoke(std::declval<const Selector &>(),
      omni::type_t<Value>{}));
    using fields_t = typename selected_member_types<
      decltype(std::declval<policy_t>().record.filter_fields),
      typename omni::meta_for<Value>::accessible_data_members_t>::type;
    return minimum_field_sizes<Selector>{}(omni::type_t<fields_t>{});
  }

  template <typename Selector>
  static size_estimate estimate_message(const Selector &selector,
    const Value &value,
    unsigned depth) {
    if (nesting_limit < depth || omni::meta_for<Value>::is_union())
      return {0, false};
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto layout = prepare_layout<Value>(policy);
    if (!layout)
      return {0, false};
    using fields =
      selected_bindings_t<const Value, decltype(policy.record.filter_fields)>;
    return fold_members(
      sum_field_sizes<Selector, typename decltype(layout)::value_type>{selector,
        *layout,
        depth + 1},
      size_estimate{0, true},
      &value,
      omni::type_t<fields>{});
  }

  template <typename Selector>
  static auto write_message(const Selector &selector,
    std::vector<std::uint8_t> *bytes,
    const Value &value,
    unsigned depth) -> compat::expected<compat::monostate, std::string> {
    if (nesting_limit < depth)
      return compat::unexpected<std::string>{
        "message nesting exceeds 64 levels"};
    if (omni::meta_for<Value>::is_union())
      return compat::unexpected<std::string>{"protobuf unions are unsupported"};
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto layout = prepare_layout<Value>(policy);
    if (!layout)
      return compat::unexpected<std::string>{layout.error()};
    using fields =
      selected_bindings_t<const Value, decltype(policy.record.filter_fields)>;
    const auto checked = try_fold_members(check_field_type{},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      &value,
      omni::type_t<fields>{});
    if (!checked)
      return checked;
    // Reuse the selected root layout for sizing before the encoding pass.
    if (!depth) {
      const auto size = fold_members(
        sum_field_sizes<Selector,
          typename decltype(layout)::value_type>{selector, *layout, depth + 1},
        size_estimate{0, true},
        &value,
        omni::type_t<fields>{});
      if (bytes->capacity() < size.bytes)
        bytes->reserve(size.exact
            ? size.bytes
            : growing_capacity(bytes->capacity(),
                size.bytes,
                bytes->max_size()));
    }
    return try_fold_members(
      write_field<Selector, typename decltype(layout)::value_type>{selector,
        bytes,
        *layout,
        depth + 1},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      &value,
      omni::type_t<fields>{});
  }

  template <typename Selector>
  static auto write(const Selector &selector,
    std::vector<std::uint8_t> *bytes,
    unsigned number,
    const Value &value,
    unsigned depth) -> compat::expected<compat::monostate, std::string> {
    const auto prefix = begin_message(bytes, number);
    return write_message(selector, bytes, value, depth)
      .transform([bytes, prefix](compat::monostate) {
        finish_message(bytes, prefix);
        return compat::monostate{};
      });
  }

  template <typename Selector>
  static bool
    read_message(const Selector &selector, reader *input, Value *value) {
    if (nesting_limit < input->depth)
      return input->fail("message nesting exceeds 64 levels");
    if (omni::meta_for<Value>::is_union())
      return input->fail("protobuf unions are unsupported");
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto layout = prepare_layout<Value>(policy);
    if (!layout)
      return input->fail(layout.error());
    using selected =
      selected_bindings_t<Value, decltype(policy.record.filter_fields)>;
    const auto checked = try_fold_members(check_field_type{},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      value,
      omni::type_t<selected>{});
    if (!checked)
      return input->fail(checked.error());
    using fields =
      typename selected_member_types<decltype(omni::fn::is_assignable),
        selected>::type;
    while (input->position < input->bytes.size()) {
      std::uint64_t tag = 0;
      if (!input->varint(&tag))
        return false;
      if (!(tag >> 3) || (tag >> 3) > 0x1fffffff)
        return input->fail("invalid protobuf field number");
      const auto found = try_fold_members(
        read_field<Selector, typename decltype(layout)::value_type>{selector,
          input,
          *layout,
          static_cast<unsigned>(tag >> 3),
          static_cast<unsigned>(tag & 7)},
        compat::expected<bool, std::string>{false},
        value,
        omni::type_t<fields>{});
      if (!found)
        return input->fail(found.error());
      if (!*found && !input->skip(tag & 7))
        return false;
    }
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &selector,
    reader *input,
    unsigned actual_wire,
    Value *value) {
    reader nested{};
    if (wire != actual_wire)
      return input->fail("message has an incompatible wire type");
    if (!input->block(&nested))
      return false;
    nested.depth = input->depth + 1;
    return read_message(selector, &nested, value)
      || input->fail(std::move(nested.error));
  }
};

// Decode/merge completes before this pass. An overwritten occurrence must not
// fail validation of the final value, especially for singular messages/maps.
struct no_schema_defaults {
  static bool visit(std::set<const void *> *) { return false; }
};

template <typename Value, typename Selector>
struct record_defaults_schema;

template <typename Value, typename Selector>
struct defaults_schema:
    compat::conditional_t<omni::is_reflected_record<Value>::value,
      record_defaults_schema<Value, Selector>, no_schema_defaults> {};

template <typename Selector>
struct defaults_schema<std::string, Selector>: no_schema_defaults {};

template <typename Value, typename Allocator, typename Selector>
struct defaults_schema<std::vector<Value, Allocator>, Selector>:
    defaults_schema<Value, Selector> {};

template <typename Key, typename Value, typename Compare, typename Allocator,
  typename Selector>
struct defaults_schema<std::map<Key, Value, Compare, Allocator>, Selector>:
    defaults_schema<Value, Selector> {};

template <typename Value, typename Selector>
struct defaults_schema<compat::optional<Value>, Selector>:
    defaults_schema<Value, Selector> {};

template <typename Selector>
struct defaults_in_fields {
  std::set<const void *> *visited;

  template <typename... Meta>
  bool operator()(
    omni::type_t<std::tuple<omni::data_member_meta_t<Meta>...>>) const {
    const bool needed[] = {false,
      defaults_schema<
        compat::remove_cv_t<typename omni::data_member_meta_t<Meta>::type>,
        Selector>::visit(this->visited)...};
    return std::find(std::begin(needed), std::end(needed), true)
      != std::end(needed);
  }
};

template <typename Value, typename Selector>
struct record_defaults_schema {
  static bool visit(std::set<const void *> *visited) {
    static const int identity = 0;
    if (!visited->insert(&identity).second)
      return false;
    using policy_type = compat::decay_t<compat::invoke_result_t<
      const Selector &, omni::type_t<Value>>>;
    if (std::tuple_size<decltype(
        std::declval<policy_type>().record.defaults_by_name)>::value != 0)
      return true;
    // Inspect types only: selector and filter closures need no default object.
    using fields = typename selected_member_types<
      decltype(std::declval<policy_type>().record.filter_fields),
      typename omni::meta_for<Value>::accessible_data_members_t>::type;
    return defaults_in_fields<Selector>{visited}(omni::type_t<fields>{});
  }
};

template <typename Value, typename Selector>
bool needs_defaults() {
  // Cache only a type-derived answer, never policy values. A runtime visited
  // set avoids multiplying template instantiations along recursive type paths.
  static const bool needed = [] {
    std::set<const void *> visited;
    return defaults_schema<Value, Selector>::visit(&visited);
  }();
  return needed;
}

// Revisit borrowed wire slices only when a policy supplies defaults. Keeping
// occurrences across fragments distinguishes omission from an explicit zero
// without attaching presence state to every ordinary decoding operation.
struct wire_occurrence {
  unsigned number;
  unsigned wire;
  // Value bytes, including a length prefix when present.
  compat::span<const compat::byte> encoded;
  // Message body for wire type 2; empty for other wire types.
  compat::span<const compat::byte> payload;
};

inline auto scan_occurrences(
  const std::vector<compat::span<const compat::byte>> &fragments)
  -> compat::expected<std::vector<wire_occurrence>, std::string> {
  std::vector<wire_occurrence> occurrences;
  for (const auto fragment : fragments) {
    reader input{fragment, 0, 0, {}};
    while (input.position < input.bytes.size()) {
      std::uint64_t tag = 0;
      if (!input.varint(&tag))
        return compat::unexpected<std::string>{std::move(input.error)};
      if (!(tag >> 3) || (tag >> 3) > 0x1fffffff)
        return compat::unexpected<std::string>{"invalid protobuf field number"};
      const auto start = input.position;
      const auto wire = static_cast<unsigned>(tag & 7);
      reader payload{};
      if (!(wire == 2 ? input.block(&payload) : input.skip(wire)))
        return compat::unexpected<std::string>{std::move(input.error)};
      occurrences.push_back({static_cast<unsigned>(tag >> 3),
        wire,
        fragment.subspan(start, input.position - start),
        payload.bytes});
    }
  }
  return occurrences;
}

inline auto message_fragments(const std::vector<wire_occurrence> &occurrences,
  unsigned number) -> std::vector<compat::span<const compat::byte>> {
  std::vector<compat::span<const compat::byte>> fragments;
  for (const auto &occurrence : occurrences)
    if (occurrence.number == number && occurrence.wire == 2)
      fragments.push_back(occurrence.payload);
  return fragments;
}

template <typename Value, typename Selector>
struct record_defaults;

struct no_value_defaults {
  template <typename Selector, typename Value>
  static auto apply(const Selector &,
    const std::vector<compat::span<const compat::byte>> &,
    Value *) -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }
};

template <typename Value, typename Selector, typename = void>
struct value_defaults:
    compat::conditional_t<omni::is_reflected_record<Value>::value,
      record_defaults<Value, Selector>,
      no_value_defaults> {};

template <typename Selector>
struct value_defaults<std::string, Selector>: no_value_defaults {};

// Only repeated messages can contain fields with defaults.
template <typename Value, typename Allocator, typename Selector>
struct value_defaults<std::vector<Value, Allocator>,
  Selector,
  compat::enable_if_t<omni::is_reflected_record<Value>::value>> {
  static auto apply(const Selector &selector,
    const std::vector<compat::span<const compat::byte>> &fragments,
    std::vector<Value, Allocator> *values)
    -> compat::expected<compat::monostate, std::string> {
    assert(fragments.size() <= values->size());
    const auto initialized = values->size() - fragments.size();
    for (std::size_t index = 0; index != values->size(); ++index) {
      // Member-initialized elements have no wire occurrence. Every decoded
      // repeated message contributes one independent element afterward.
      const std::vector<compat::span<const compat::byte>> input =
        index < initialized
        ? std::vector<compat::span<const compat::byte>>{}
        : std::vector<compat::span<const compat::byte>>{
            fragments[index - initialized]};
      const auto applied = value_defaults<Value, Selector>::apply(selector,
        input, std::addressof((*values)[index]));
      if (!applied)
        return applied;
    }
    return compat::monostate{};
  }
};

template <typename Key, typename Value, typename Compare, typename Allocator,
  typename Selector>
struct value_defaults<std::map<Key, Value, Compare, Allocator>, Selector> {
  static auto apply(const Selector &selector,
    const std::vector<compat::span<const compat::byte>> &fragments,
    std::map<Key, Value, Compare, Allocator> *values)
    -> compat::expected<compat::monostate, std::string> {
    std::map<Key, std::vector<compat::span<const compat::byte>>, Compare>
      entries{values->key_comp()};
    for (const auto fragment : fragments) {
      const auto fields = scan_occurrences({fragment});
      if (!fields)
        return compat::unexpected<std::string>{fields.error()};
      Key key{};
      for (const auto &field : *fields) {
        if (field.number != 1
          || !accepts_wire(omni::type_t<Key>{}, field.wire))
          continue;
        reader input{field.encoded, 0, 0, {}};
        if (!codec<Key>::read(selector, &input, field.wire, &key))
          return compat::unexpected<std::string>{std::move(input.error)};
      }
      // Keep only the winning map entry's message fragments, using the
      // destination's comparator to preserve its key-equivalence behavior.
      entries[std::move(key)] = message_fragments(*fields, 2);
    }
    const std::vector<compat::span<const compat::byte>> absent;
    for (auto &entry : *values) {
      const auto found = entries.find(entry.first);
      const auto applied = value_defaults<Value, Selector>::apply(selector,
        found == entries.end() ? absent : found->second,
        std::addressof(entry.second));
      if (!applied)
        return applied;
    }
    return compat::monostate{};
  }
};

template <typename Value, typename Selector>
struct value_defaults<compat::optional<Value>, Selector> {
  static auto apply(const Selector &selector,
    const std::vector<compat::span<const compat::byte>> &fragments,
    compat::optional<Value> *value)
    -> compat::expected<compat::monostate, std::string> {
    return *value
      ? value_defaults<Value, Selector>::apply(selector, fragments,
        std::addressof(**value))
      : compat::expected<compat::monostate, std::string>{compat::monostate{}};
  }
};

template <typename Selector, typename Groups, typename Layout>
struct apply_field_defaults {
  const Selector &selector;
  const Groups &groups;
  const Layout &layout;
  const std::vector<wire_occurrence> &occurrences;

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_binding_t, Field>()))
  auto operator()(compat::monostate, Field field) const
    -> compat::expected<compat::monostate, std::string> {
    if (!mapping::reflected_scope::detail::valid_field_defaults<
          typename Field::meta>(this->groups,
          compat::make_index_sequence<std::tuple_size<Groups>::value>{}))
      return compat::unexpected<std::string>{
        std::string{field.name()} + ": invalid default producer"};
    const auto number = this->layout.template number<Field>();
    const bool supplied = std::any_of(this->occurrences.begin(),
      this->occurrences.end(), [number](const wire_occurrence &occurrence) {
        return occurrence.number == number
          && accepts_wire(omni::type_t<typename Field::type>{},
            occurrence.wire);
      });
    if (!supplied) {
      // Share the producer contract with other mappings: nullary or metadata
      // arguments, with typed-name selection before unrelated callback probes.
      compat::optional<typename Field::type> replacement;
      mapping::reflected_scope::detail::record_field_default<
        typename Field::meta> configured{&replacement, false};
      this->groups | omni::fn::each(std::ref(configured));
      if (configured.found)
        return store_field(field, std::move(*replacement));
    }
    if (!needs_defaults<typename Field::type, Selector>())
      return compat::monostate{};
    typename Field::type value = std::move(field).value();
    return value_defaults<typename Field::type, Selector>::apply(this->selector,
      message_fragments(this->occurrences, number),
      &value)
      .and_then([field, &value](compat::monostate) {
        return store_field(field, std::move(value));
      });
  }
};

template <typename Value, typename Selector>
struct record_defaults {
  static auto apply(const Selector &selector,
    const std::vector<compat::span<const compat::byte>> &fragments,
    Value *value) -> compat::expected<compat::monostate, std::string> {
    const auto occurrences = scan_occurrences(fragments);
    if (!occurrences)
      return compat::unexpected<std::string>{occurrences.error()};
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto layout = prepare_layout<Value>(policy);
    if (!layout)
      return compat::unexpected<std::string>{layout.error()};
    using selected =
      selected_bindings_t<Value, decltype(policy.record.filter_fields)>;
    using fields =
      typename selected_member_types<decltype(omni::fn::is_assignable),
        selected>::type;
    return try_fold_members(
      apply_field_defaults<Selector,
        decltype(policy.record.defaults_by_name),
        typename decltype(layout)::value_type>{selector,
        policy.record.defaults_by_name,
        *layout,
        *occurrences},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      value,
      omni::type_t<fields>{});
  }
};

template <typename Value>
struct record_validation;

template <typename Value>
struct scalar_validation {
  template <typename Selector>
  static auto apply(const Selector &, Value *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }
};

// Wrapper specializations below must win over generic reflected metadata.
template <typename Value, typename = void>
struct validate_value:
    compat::conditional_t<omni::is_reflected_record<Value>::value,
      record_validation<Value>,
      scalar_validation<Value>> {};

template <typename Value, typename Allocator>
struct validate_value<std::vector<Value, Allocator>> {
  template <typename Selector>
  static auto apply(const Selector &selector,
    std::vector<Value, Allocator> *values)
    -> compat::expected<compat::monostate, std::string> {
    // Scalar elements have no nested record policy to validate.
    if (std::is_arithmetic<Value>::value || std::is_enum<Value>::value
      || std::is_same<std::string, Value>::value)
      return compat::monostate{};
    for (auto &value : *values) {
      const auto checked =
        validate_value<Value>::apply(selector, std::addressof(value));
      if (!checked)
        return checked;
    }
    return compat::monostate{};
  }
};

// vector<bool> exposes proxy references; Boolean elements have no nested
// fields.
template <typename Allocator>
struct validate_value<std::vector<bool, Allocator>> {
  template <typename Selector>
  static auto apply(const Selector &, std::vector<bool, Allocator> *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }
};

template <typename Key, typename Value, typename Compare, typename Allocator>
struct validate_value<std::map<Key, Value, Compare, Allocator>> {
  template <typename Selector>
  static auto apply(const Selector &selector,
    std::map<Key, Value, Compare, Allocator> *values)
    -> compat::expected<compat::monostate, std::string> {
    // Container-level validators still run on the enclosing field.
    if (std::is_arithmetic<Value>::value || std::is_enum<Value>::value
      || std::is_same<std::string, Value>::value)
      return compat::monostate{};
    for (auto &entry : *values) {
      const auto checked =
        validate_value<Value>::apply(selector, std::addressof(entry.second));
      if (!checked)
        return checked;
    }
    return compat::monostate{};
  }
};

template <typename Value>
struct validate_value<compat::optional<Value>> {
  template <typename Selector>
  static auto apply(const Selector &selector, compat::optional<Value> *value)
    -> compat::expected<compat::monostate, std::string> {
    return *value
      ? validate_value<Value>::apply(selector, std::addressof(**value))
      : compat::expected<compat::monostate, std::string>{compat::monostate{}};
  }
};

template <typename Check, typename Value, typename = void>
struct is_validator_for: std::false_type {};

template <typename Check, typename Value>
struct is_validator_for<Check,
  Value,
  compat::void_t<typename compat::decay_t<
    compat::invoke_result_t<Check, Value &&>>::value_type>>:
    std::is_same<Value,
      typename compat::decay_t<
        compat::invoke_result_t<Check, Value &&>>::value_type> {};

template <bool AcceptsValue>
struct validate_with_case;

// Shared expectations carry an error category; Protobuf results own text.
inline std::string validation_error(fn::expect::error) {
  return "value does not satisfy constraints";
}

template <typename Error>
std::string validation_error(const Error &value) {
  const compat::string_view error{value};
  return error.empty() ? std::string{}
                       : std::string{error.data(), error.size()};
}

template <>
struct validate_with_case<false> {
  template <typename Check, typename Value>
  auto operator()(const Check &, Value *) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::unexpected<std::string>{
      "field validator does not accept its configured value type"};
  }
};

template <>
struct validate_with_case<true> {
  template <typename Check, typename Value>
  auto operator()(const Check &check, Value *value) const
    -> compat::expected<compat::monostate, std::string> {
    auto checked = compat::invoke(check, std::move(*value));
    static_assert(traits::is_expected_like<decltype(checked)>::value,
      "Protobuf validators return expected<T, Error>");
    // Expected-like user results need not expose monadic error transforms.
    if (!checked)
      return compat::unexpected<std::string>{validation_error(checked.error())};
    *value = std::move(*checked);
    return compat::monostate{};
  }
};

OMNI_CONSTRAINED_TEMPLATE((typename Field, typename Value),
  (omni::traits::is<omni::data_member_meta_t, Field>()))
struct validate_group {
  Field field;
  Value *value;

  // Type-carried names exclude unrelated callbacks before probing their bodies.
  OMNI_CONSTRAINED_TEMPLATE((typename Group),
    (!std::tuple_element<0, Group>::type::equals(Field::name())))
  auto select(const Group &) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Group),
    (std::tuple_element<0, Group>::type::equals(Field::name())))
  auto select(const Group &group) const
    -> compat::expected<compat::monostate, std::string> {
    return checked(group);
  }

  template <typename Group>
  auto checked(const Group &group) const
    -> compat::expected<compat::monostate, std::string> {
    return validate_with_case<is_validator_for<
      decltype(std::get<1>(group)), Value>::value>{}(
      std::get<1>(group), this->value);
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Group),
    (traits::is_static_string<
      typename std::tuple_element<0, Group>::type>::value))
  auto operator()(compat::monostate, const Group &group) const
    -> compat::expected<compat::monostate, std::string> {
    return select(group);
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Group),
    (!traits::is_static_string<
      typename std::tuple_element<0, Group>::type>::value))
  auto operator()(compat::monostate, const Group &group) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::string_view{std::get<0>(group)}
        == compat::string_view{this->field.name()}
      ? checked(group)
      : compat::expected<compat::monostate, std::string>{compat::monostate{}};
  }
};

template <typename Selector, typename Groups>
struct validate_field {
  const Selector &selector;
  const Groups &groups;

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_binding_t, Field>()))
  auto operator()(compat::monostate, Field field) const
    -> compat::expected<compat::monostate, std::string> {
    typename Field::type value = std::move(field).value();
    return validate_value<typename Field::type>::apply(this->selector, &value)
      .and_then([this, &value](compat::monostate) {
        return omni::fn::try_fold(
          validate_group<typename Field::meta, typename Field::type>{{},
            &value},
          compat::expected<compat::monostate, std::string>{compat::monostate{}},
          this->groups);
      })
      .and_then([field, &value](compat::monostate) {
        return store_field(field, std::move(value));
      });
  }
};

template <typename Value>
struct record_validation {
  template <typename Selector>
  static auto apply(const Selector &selector, Value *value)
    -> compat::expected<compat::monostate, std::string> {
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto layout = prepare_layout<Value>(policy);
    if (!layout)
      return compat::unexpected<std::string>{layout.error()};
    using selected =
      selected_bindings_t<Value, decltype(policy.record.filter_fields)>;
    using fields =
      typename selected_member_types<decltype(omni::fn::is_assignable),
        selected>::type;
    const auto checked = try_fold_members(
      validate_field<Selector, decltype(policy.record.validate_fields)>{
        selector,
        policy.record.validate_fields},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      value,
      omni::type_t<fields>{});
    if (!checked)
      return checked;
    return finish(policy.record.finalize, value);
  }

  static auto finish(const omni::fn::identity &, Value *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }

  template <typename Finalize>
  static auto finish(const Finalize &finalize, Value *value)
    -> compat::expected<compat::monostate, std::string> {
    return validate_with_case<
      is_validator_for<const Finalize &, Value>::value>{}(finalize, value);
  }
};

// The default selector never supplies defaults. Retain the existing postpass
// because it also checks field numbering for omitted nested records.
template <typename Value>
auto finish_read(const select_policy_t &selector,
  compat::span<const compat::byte>,
  Value *value) -> compat::expected<compat::monostate, std::string> {
  return validate_value<Value>::apply(selector, value);
}

template <typename Selector, typename Value>
auto finish_read(const Selector &selector,
  compat::span<const compat::byte> bytes,
  Value *value) -> compat::expected<compat::monostate, std::string> {
  if (needs_defaults<Value, Selector>()) {
    const auto applied = record_defaults<Value, Selector>::apply(selector,
      {bytes}, value);
    if (!applied)
      return applied;
  }
  return validate_value<Value>::apply(selector, value);
}

constexpr bool identifier_character(char c, bool first) {
  return ('a' <= c && 'z' >= c) || ('A' <= c && 'Z' >= c) || '_' == c
    || (!first && '0' <= c && '9' >= c);
}

constexpr bool valid_identifier(compat::string_view name,
  std::size_t index = 0) {
  return index == name.size()
    ? index != 0
    : identifier_character(name[index], index == 0)
      && valid_identifier(name, index + 1);
}

// TODO: [high] Use shared type/component-name overrides, with this sanitized
// name as the default.
inline std::string identifier(std::string text) {
  for (auto &c : text) {
    if (!identifier_character(c, false))
      c = '_';
  }
  if (text.empty() || ('0' <= text.front() && '9' >= text.front()))
    text.insert(text.begin(), '_');
  return text;
}

// Retain original names so two distinct C++ types cannot silently collapse
// to one sanitized protobuf identifier.
struct schema_output {
  std::string text;
  std::map<std::string, std::string> types;

  auto enter(const std::string &name, const std::string &original)
    -> compat::expected<bool, std::string> {
    const auto found = this->types.find(name);
    if (found != this->types.end()) {
      if (found->second != original)
        return compat::unexpected<std::string>{
          "C++ types have the same protobuf schema name"};
      return false;
    }
    this->types.emplace(name, original);
    return true;
  }
};

template <typename Value>
struct record_schema;

template <typename Value>
struct unsupported_schema {
  static std::string name() {
    return {};
  }

  template <typename Selector>
  static auto define(const Selector &, schema_output *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::unexpected<std::string>{"unsupported protobuf field type"};
  }
};

template <typename Value, typename = void>
struct schema:
    compat::conditional_t<omni::is_reflected_record<Value>::value,
      record_schema<Value>,
      unsupported_schema<Value>> {};

template <typename Value>
struct schema<Value, compat::enable_if_t<std::is_integral<Value>::value>> {
  static std::string name() {
    return std::is_same<bool, Value>::value ? "bool"
      : std::is_signed<Value>::value
      ? (4 >= sizeof(Value) ? "int32" : "int64")
      : (4 >= sizeof(Value) ? "uint32" : "uint64");
  }

  template <typename Selector>
  static auto define(const Selector &, schema_output *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }
};

template <typename Value>
struct schema<Value,
  compat::enable_if_t<std::is_floating_point<Value>::value>> {
  static std::string name() {
    return 4 == sizeof(Value) ? "float" : "double";
  }

  template <typename Selector>
  static auto define(const Selector &, schema_output *)
    -> compat::expected<compat::monostate, std::string> {
    const auto error = representation<Value>::error();
    return error.empty()
      ? compat::expected<compat::monostate, std::string>{compat::monostate{}}
      : compat::expected<compat::monostate, std::string>{
          compat::unexpected<std::string>{error}};
  }
};

template <typename Value>
struct schema<Value,
  compat::enable_if_t<std::is_same<Value, std::string>::value
    || traits::is_byte_array<Value>::value>> {
  static std::string name() {
    return traits::is_byte_array<Value>::value ? "bytes" : "string";
  }

  template <typename Selector>
  static auto define(const Selector &, schema_output *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }
};

// Keep declaration order. ProtoJSON emits the first name for each number.
using enum_symbols = std::vector<std::pair<std::string, std::int64_t>>;

// protoc compares the suffix after removing the enum prefix and converting
// underscore-separated words to PascalCase. BUSY and busy collide, but
// un_specified and unspecified remain distinct.
inline std::string enum_symbol_key(const std::string &name) {
  std::string key;
  bool first = true;
  for (char c : name) {
    if ('_' == c) {
      first = true;
      continue;
    }
    if (first && 'a' <= c && c <= 'z')
      c = static_cast<char>(c - 'a' + 'A');
    else if (!first && 'A' <= c && c <= 'Z')
      c = static_cast<char>(c - 'A' + 'a');
    key += c;
    first = false;
  }
  return key;
}

template <typename Names>
struct valid_enum_identifiers;

template <typename... Names>
struct valid_enum_identifiers<std::tuple<Names...>>:
    compat::conjunction<
      compat::bool_constant<valid_identifier(Names::view())>...> {};

struct append_enum_aliases {
  enum_symbols &symbols;
  compat::string_view original;
  std::int64_t number;

  template <typename Key,
    typename... Alias,
    template <typename, typename> class Pair>
  void operator()(const Pair<Key, std::tuple<Alias...>> &) const {
    if (!Key::equals(this->original))
      return;
    const std::array<compat::string_view, sizeof...(Alias)> aliases{
      {Alias::view()...}};
    for (const auto name : aliases)
      this->symbols.emplace_back(std::string{name.data(), name.size()},
        this->number);
  }
};

template <typename Value>
struct schema<Value, compat::enable_if_t<std::is_enum<Value>::value>> {
  static std::string name() {
    return identifier(omni::meta_for<Value>::qualified_type_name());
  }

  template <typename Selector>
  static auto define(const Selector &selector, schema_output *output)
    -> compat::expected<compat::monostate, std::string> {
    const auto type = name();
    const auto entered =
      output->enter(type, omni::meta_for<Value>::qualified_type_name());
    if (!entered)
      return compat::unexpected<std::string>{entered.error()};
    if (!*entered)
      return compat::monostate{};
    const auto error = representation<Value>::error();
    if (!error.empty())
      return compat::unexpected<std::string>{error};
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    using policy_type = compat::remove_cvref_t<decltype(policy)>;
    static_assert(mapping::is_enum_policy<policy_type>::value,
      "Select an enum_policy for Protobuf enum types");
    static_assert(
      mapping::reflected_scope::detail::valid_bound_enum_policy<Value,
        policy_type>::value,
      "Enum policy keys or aliases conflict with enumerators");
    using table =
      mapping::detail::policy_names<decltype(policy.aliases_by_name),
        decltype(policy.name_overrides)>;
    static_assert(
      valid_enum_identifiers<typename table::external_strings>::value,
      "Protobuf enum names and aliases must match [A-Za-z_][A-Za-z0-9_]*");
    constexpr auto names = omni::meta_for<Value>::enumerators();
    enum_symbols symbols;
    std::set<std::int64_t> values;
    for (const auto &entry : names) {
      const auto number = static_cast<std::int64_t>(entry.first);
      values.insert(number);
      const auto name =
        mapping::resolve_name(policy.name_overrides, entry.second);
      symbols.emplace_back(identifier(std::string{name.data(), name.size()}),
        number);
      policy.aliases_by_name
        | omni::fn::each(append_enum_aliases{symbols, entry.second, number});
    }
    std::map<std::string, const enum_symbols::value_type *> reserved;
    for (const auto &symbol : symbols) {
      const auto inserted =
        reserved.emplace(enum_symbol_key(symbol.first), &symbol);
      const auto &previous = *inserted.first->second;
      if (!inserted.second
        && (previous.second != symbol.second || previous.first == symbol.first))
        return compat::unexpected<std::string>{
          "Conflicting Protobuf enum names in " + type + ": " + previous.first
          + " and " + symbol.first};
    }
    output->text += "enum " + type + " {\n";
    if (values.size() != symbols.size())
      output->text += "  option allow_alias = true;\n";
    if (!values.count(0)) {
      std::string zero = "unspecified";
      for (unsigned suffix = 1; reserved.count(enum_symbol_key(zero)); ++suffix)
        zero = "unspecified" + std::to_string(suffix);
      output->text += "  " + type + '_' + zero + " = 0;\n";
    }
    for (const bool zero : {true, false}) {
      for (const auto &symbol : symbols) {
        if (zero == (0 == symbol.second))
          output->text += "  " + type + '_' + symbol.first + " = "
            + std::to_string(symbol.second) + ";\n";
      }
    }
    output->text += "}\n";
    return compat::monostate{};
  }
};

template <typename Value, typename Allocator>
struct schema<std::vector<Value, Allocator>,
  compat::enable_if_t<
    !traits::is_byte_array<std::vector<Value, Allocator>>::value>> {
  static std::string name() {
    return "repeated " + schema<Value>::name();
  }

  template <typename Selector>
  static auto define(const Selector &selector, schema_output *output)
    -> compat::expected<compat::monostate, std::string> {
    const auto error = representation<std::vector<Value, Allocator>>::error();
    return error.empty() ? schema<Value>::define(selector, output)
                         : compat::expected<compat::monostate, std::string>{
                             compat::unexpected<std::string>{error}};
  }
};

template <typename Key, typename Value, typename Compare, typename Allocator>
struct schema<std::map<Key, Value, Compare, Allocator>> {
  static std::string name() {
    return "map<" + schema<Key>::name() + ", " + schema<Value>::name() + ">";
  }

  template <typename Selector>
  static auto define(const Selector &selector, schema_output *output)
    -> compat::expected<compat::monostate, std::string> {
    const auto error =
      representation<std::map<Key, Value, Compare, Allocator>>::error();
    return error.empty() ? schema<Value>::define(selector, output)
                         : compat::expected<compat::monostate, std::string>{
                             compat::unexpected<std::string>{error}};
  }
};

template <typename Value>
struct schema<compat::optional<Value>> {
  static std::string name() {
    return "optional " + schema<Value>::name();
  }

  template <typename Selector>
  static auto define(const Selector &selector, schema_output *output)
    -> compat::expected<compat::monostate, std::string> {
    const auto error = representation<compat::optional<Value>>::error();
    return error.empty() ? schema<Value>::define(selector, output)
                         : compat::expected<compat::monostate, std::string>{
                             compat::unexpected<std::string>{error}};
  }
};

template <typename Selector, typename Layout, typename RecordPolicy>
struct schema_field {
  const Selector &selector;
  const Layout &layout;
  const RecordPolicy &record;
  schema_output *output;
  std::string *fields;

  OMNI_CONSTRAINED_TEMPLATE((typename Field),
    (omni::traits::is<omni::data_member_meta_t, Field>()))
  auto operator()(compat::monostate, Field field) const
    -> compat::expected<compat::monostate, std::string> {
    using value_type = compat::remove_cv_t<typename Field::type>;
    const auto defined =
      schema<value_type>::define(this->selector, this->output);
    if (!defined)
      return defined;
    // Query availability without invoking a default producer. Explicit scalar
    // presence preserves a supplied zero through Google's serialization.
    mapping::reflected_scope::detail::record_field_default<Field> configured{
      nullptr,
      false};
    this->record.defaults_by_name | omni::fn::each(std::ref(configured));
    const bool explicit_presence = configured.found
      && (std::is_arithmetic<value_type>::value
        || std::is_enum<value_type>::value
        || std::is_same<std::string, value_type>::value
        || traits::is_byte_array<value_type>::value);
    // Only the selected token type matters. Evaluating the lookup emits
    // per-field calls even for empty policies in unoptimized builds.
    using token = compat::remove_cvref_t<decltype(omni::lookup_dict(
      this->record.name_overrides,
      field,
      field_name_text<Field>{}))>;
    constexpr auto name = token::str();
    static_assert(valid_identifier(token::view()),
      "Protobuf field names must match [A-Za-z_][A-Za-z0-9_]*");
    *this->fields += std::string{"  "} + (explicit_presence ? "optional " : "")
      + schema<value_type>::name() + " " + name + " = "
      + std::to_string(this->layout.template number<Field>()) + ";\n";
    return compat::monostate{};
  }
};

template <typename Value>
struct record_schema {
  static std::string name() {
    return identifier(omni::meta_for<Value>::qualified_type_name());
  }

  template <typename Selector>
  static auto define(const Selector &selector, schema_output *output)
    -> compat::expected<compat::monostate, std::string> {
    const auto type = name();
    const auto entered =
      output->enter(type, omni::meta_for<Value>::qualified_type_name());
    if (!entered)
      return compat::unexpected<std::string>{entered.error()};
    if (!*entered)
      return compat::monostate{};
    if (omni::meta_for<Value>::is_union())
      return compat::unexpected<std::string>{"protobuf unions are unsupported"};
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto layout = prepare_layout<Value>(policy);
    if (!layout)
      return compat::unexpected<std::string>{layout.error()};
    using selected =
      typename selected_member_types<decltype(policy.record.filter_fields),
        typename omni::meta_for<Value>::accessible_data_members_t>::type;
    std::string fields;
    const auto defined = try_fold_members(
      schema_field<Selector,
        typename decltype(layout)::value_type,
        decltype(policy.record)>{selector,
        *layout,
        policy.record,
        output,
        &fields},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      omni::type_t<selected>{});
    if (!defined)
      return defined;
    output->text += "message " + type + " {\n" + fields + "}\n";
    return compat::monostate{};
  }
};

template <typename Record, typename Selector>
struct serialize_record {
  const Record &value;
  const Selector &selector;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<std::vector<std::uint8_t>, std::string> {
    std::vector<std::uint8_t> bytes;
    return codec<Record>::write_message(this->selector, &bytes, this->value, 0)
      .transform([&bytes](compat::monostate) { return std::move(bytes); });
  }
};

template <typename Record, typename Selector>
struct deserialize_record {
  compat::span<const compat::byte> bytes;
  const Selector &selector;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<Record, std::string> {
    Record value{};
    reader input{this->bytes, 0, 0, {}};
    if (!codec<Record>::read_message(this->selector, &input, &value))
      return compat::unexpected<std::string>{std::move(input.error)};
    return finish_read(this->selector, this->bytes, &value)
      .transform([&value](compat::monostate) { return std::move(value); });
  }
};

template <typename Record, typename Selector>
struct render_schema {
  const Selector &selector;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<std::string, std::string> {
    schema_output output{"syntax = \"proto3\";\n\n", {}};
    return schema<Record>::define(this->selector, &output)
      .transform([&output](compat::monostate) {
        return std::move(output.text);
      });
  }
};

} // namespace detail
} // namespace reflected_scope

template <typename SelectPolicy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value))
auto serialize_t<SelectPolicy>::
  operator()(const Record &value) const
  -> compat::expected<std::vector<std::uint8_t>, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::serialize_record<Record, SelectPolicy>{value,
      this->select_policy},
    omni::type_t<Record>{});
}

template <typename SelectPolicy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value
    && std::is_default_constructible<Record>::value))
auto deserialize_t<SelectPolicy>::
  operator()(omni::type_t<Record>, compat::span<const compat::byte> bytes) const
  -> compat::expected<Record, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::deserialize_record<Record, SelectPolicy>{bytes,
      this->select_policy},
    omni::type_t<Record>{});
}

template <typename SelectPolicy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value))
auto render_proto_t<SelectPolicy>::
  operator()(omni::type_t<Record>) const
  -> compat::expected<std::string, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::render_schema<Record, SelectPolicy>{
      this->select_policy},
    omni::type_t<Record>{});
}

} // namespace protobuf
} // namespace omni
