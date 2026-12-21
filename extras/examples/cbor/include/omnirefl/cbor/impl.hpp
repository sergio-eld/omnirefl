// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik

#pragma once

#include <omnirefl/extensions/expect.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/functional.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace omni {
namespace cbor {
namespace detail {

constexpr unsigned nesting_limit = 64;

template <typename Range>
bool utf8(const Range &data) {
  for (std::size_t index = 0; index < data.size();) {
    const auto first = static_cast<unsigned char>(data[index++]);
    if (0x80 > first)
      continue;
    const unsigned count = 0xc2 <= first && 0xdf >= first ? 1
      : 0xe0 <= first && 0xef >= first                    ? 2
      : 0xf0 <= first && 0xf4 >= first
      ? 3
      : 0;
    if (!count || count > data.size() - index)
      return false;
    std::uint32_t code = first & (0x7f >> count);
    for (unsigned part = 0; part < count; ++part) {
      const auto next = static_cast<unsigned char>(data[index++]);
      if (0x80 != (next & 0xc0))
        return false;
      code = (code << 6) | (next & 0x3f);
    }
    if ((1 == count && 0x80 > code) || (2 == count && 0x800 > code)
      || (3 == count && 0x10000 > code) || 0x10ffff < code
      || (0xd800 <= code && 0xdfff >= code))
      return false;
  }
  return true;
}

inline void
  head(std::vector<std::uint8_t> *output, unsigned major, std::uint64_t value) {
  if (24 > value) {
    output->push_back(static_cast<std::uint8_t>((major << 5) | value));
    return;
  }
  const unsigned width = 0xff >= value ? 1
    : 0xffff >= value                  ? 2
    : 0xffffffffULL >= value
    ? 4
    : 8;
  output->push_back(static_cast<std::uint8_t>((major << 5)
    | (1 == width    ? 24
        : 2 == width ? 25
        : 4 == width
        ? 26
        : 27)));
  for (unsigned offset = width; offset; --offset)
    output->push_back(static_cast<std::uint8_t>(value >> (8 * (offset - 1))));
}

template <typename Selector>
struct writer {
  const Selector &select_policy;
  std::vector<std::uint8_t> bytes;
  std::string error;

  bool fail(std::string message) {
    if (this->error.empty())
      this->error = std::move(message);
    return false;
  }
};

struct reader {
  compat::span<const compat::byte> source;
  unknown_policy unknown_fields;
  std::size_t position;
  unsigned depth;
  std::string error;

  bool fail(std::string message) {
    if (this->error.empty())
      this->error = std::move(message);
    return false;
  }

  bool head(unsigned *major, std::uint64_t *argument) {
    if (this->position == this->source.size())
      return this->fail("truncated CBOR item");
    const auto byte =
      static_cast<unsigned char>(this->source[this->position++]);
    *major = byte >> 5;
    const unsigned additional = byte & 31;
    if (24 > additional) {
      *argument = additional;
      return true;
    }
    if (27 < additional)
      return this->fail(
        "indefinite-length and reserved CBOR items are unsupported");
    const unsigned width = 1U << (additional - 24);
    if (width > this->source.size() - this->position)
      return this->fail("truncated CBOR argument");
    *argument = 0;
    for (unsigned index = 0; index < width; ++index)
      *argument = (*argument << 8)
        | static_cast<unsigned char>(this->source[this->position++]);
    return !(7 == *major && 24 == additional && 32 > *argument)
      || this->fail("invalid CBOR simple value");
  }

  bool skip() {
    unsigned major = 0;
    std::uint64_t argument = 0;
    if (!this->head(&major, &argument))
      return false;
    if (2 == major || 3 == major) {
      if (argument > this->source.size() - this->position)
        return this->fail("truncated CBOR string");
      if (3 == major
        && !utf8(this->source.subspan(this->position,
          static_cast<std::size_t>(argument))))
        return this->fail("invalid UTF-8 text");
      this->position += static_cast<std::size_t>(argument);
      return true;
    }
    if (4 == major || 5 == major || 6 == major) {
      if (nesting_limit <= this->depth)
        return this->fail("CBOR nesting exceeds 64 levels");
      if (6 != major
        && argument
          > (this->source.size() - this->position) / (5 == major ? 2 : 1))
        return this->fail("truncated CBOR container");
      const auto count = 6 == major ? 1 : argument * (5 == major ? 2 : 1);
      ++this->depth;
      for (std::uint64_t index = 0; index < count; ++index) {
        if (!this->skip())
          return false;
      }
      --this->depth;
    }
    return true;
  }
};

} // namespace detail

namespace reflected_scope {
namespace detail {

using omni::cbor::detail::head;
using omni::cbor::detail::nesting_limit;
using omni::cbor::detail::reader;
using omni::cbor::detail::utf8;
using omni::cbor::detail::writer;

// Explicit scalar and container specializations take precedence over records,
// even when compatibility wrappers have their own reflected metadata.
template <typename Value>
struct record_codec;

template <typename Value, typename = void>
struct codec: record_codec<Value> {};

struct field_names {
  template <typename... Field>
  auto operator()(omni::data_member_meta_t<Field>... field) const
    -> std::array<compat::string_view, sizeof...(Field)> {
    return {{compat::string_view{field.name()}...}};
  }
};

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_integral<Value>::value
    && !std::is_same<bool, Value>::value>::type> {
  template <typename Schema>
  static std::string schema(Schema &) {
    return std::to_string((std::numeric_limits<Value>::min)()) + ".."
      + std::to_string((std::numeric_limits<Value>::max)());
  }

  template <typename Selector>
  static bool write(writer<Selector> *output, Value value, unsigned) {
    const bool negative = std::is_signed<Value>::value && 0 > value;
    head(&output->bytes,
      negative ? 1 : 0,
      negative
        ? static_cast<std::uint64_t>(-(value + 1))
        : static_cast<std::uint64_t>(value));
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &, reader *input, Value *value) {
    unsigned major = 0;
    std::uint64_t argument = 0;
    if (!input->head(&major, &argument))
      return false;
    if (1 < major || (1 == major && !std::is_signed<Value>::value)
      || argument
        > static_cast<std::uint64_t>((std::numeric_limits<Value>::max)()))
      return input->fail("expected an integer within the field's range");
    *value = 1 == major
      ? static_cast<Value>(-1 - static_cast<Value>(argument))
      : static_cast<Value>(argument);
    return true;
  }
};

template <>
struct codec<bool> {
  template <typename Schema>
  static std::string schema(Schema &) {
    return "bool";
  }

  template <typename Selector>
  static bool write(writer<Selector> *output, bool value, unsigned) {
    output->bytes.push_back(value ? 0xf5 : 0xf4);
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &, reader *input, bool *value) {
    if (input->position == input->source.size())
      return input->fail("truncated boolean");
    const auto tag =
      static_cast<unsigned char>(input->source[input->position++]);
    if (0xf4 != tag && 0xf5 != tag)
      return input->fail("expected a boolean");
    *value = 0xf5 == tag;
    return true;
  }
};

// Unfixed enums cannot be forward declared for generated metadata.
OMNI_CONSTRAINED_TEMPLATE((typename Value),
  (!omni::is_reflected_enum<Value>::value))
constexpr bool fixed_enum() {
  return false;
}

OMNI_CONSTRAINED_TEMPLATE((typename Value),
  (omni::is_reflected_enum<Value>::value))
constexpr bool fixed_enum() {
  return omni::meta_for<Value>::has_fixed_underlying_type();
}

template <typename Value>
struct codec<Value, typename std::enable_if<std::is_enum<Value>::value>::type> {
  using underlying = typename std::underlying_type<Value>::type;
  template <typename Schema>
  static std::string schema(Schema &context) {
    if (context.input && !fixed_enum<Value>())
      context.error =
        "CBOR enum input requires a reflected enum with a fixed underlying type";
    return codec<underlying>::schema(context);
  }

  template <typename Selector>
  static bool write(writer<Selector> *output, Value value, unsigned depth) {
    return codec<underlying>::write(output,
      static_cast<underlying>(value),
      depth);
  }

  template <typename Selector>
  static bool read(const Selector &selector, reader *input, Value *value) {
    underlying number{};
    if (!codec<underlying>::read(selector, input, &number))
      return false;
    // Converting out-of-range integers to an unfixed enum is undefined.
    if (!fixed_enum<Value>())
      return input->fail("CBOR enum value " + std::to_string(number)
        + " requires a reflected enum with fixed underlying type");
    *value = static_cast<Value>(number);
    return true;
  }
};

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_floating_point<Value>::value>::type> {
  static_assert(4 == sizeof(float) && 8 == sizeof(double),
    "CBOR mapping requires 32-bit float and 64-bit double");
  static_assert(4 == sizeof(Value) || 8 == sizeof(Value),
    "CBOR supports float and double");
  static_assert(std::numeric_limits<Value>::is_iec559,
    "CBOR requires IEEE 754 floats");

  template <typename Schema>
  static std::string schema(Schema &context) {
    return context.input ? "float" : sizeof(Value) == 4 ? "float32" : "float64";
  }

  template <typename Selector>
  static bool write(writer<Selector> *output, Value value, unsigned) {
    using bits = typename std::conditional<4 == sizeof(Value),
      std::uint32_t,
      std::uint64_t>::type;
    bits raw = 0;
    std::memcpy(&raw, &value, sizeof(Value));
    output->bytes.push_back(4 == sizeof(Value) ? 0xfa : 0xfb);
    for (unsigned offset = sizeof(Value); offset; --offset)
      output->bytes.push_back(
        static_cast<std::uint8_t>(raw >> (8 * (offset - 1))));
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &, reader *input, Value *value) {
    if (input->position == input->source.size())
      return input->fail("truncated floating-point value");
    const auto tag = static_cast<unsigned char>(input->source[input->position]);
    unsigned major = 0;
    std::uint64_t argument = 0;
    if (!input->head(&major, &argument))
      return false;
    double result = 0;
    if (0xf9 == tag) {
      const unsigned exponent = (argument >> 10) & 31;
      const unsigned fraction = argument & 1023;
      result = 31 == exponent
        ? (fraction ? (std::numeric_limits<double>::quiet_NaN)()
                    : (std::numeric_limits<double>::infinity)())
        : std::ldexp(static_cast<double>(fraction + (exponent ? 1024 : 0)),
            exponent ? static_cast<int>(exponent) - 25 : -24);
      if (argument & 0x8000)
        result = -result;
    } else if (0xfa == tag) {
      const auto raw = static_cast<std::uint32_t>(argument);
      float number = 0;
      std::memcpy(&number, &raw, sizeof(number));
      result = number;
    } else if (0xfb == tag) {
      std::memcpy(&result, &argument, sizeof(result));
    } else {
      return input->fail("expected a floating-point value");
    }
    if (std::isfinite(result)
      && (result > (std::numeric_limits<Value>::max)()
        || result < -(std::numeric_limits<Value>::max)()))
      return input->fail("floating-point value is out of range");
    *value = static_cast<Value>(result);
    return true;
  }
};

template <>
struct codec<std::string> {
  template <typename Schema>
  static std::string schema(Schema &) {
    return "tstr";
  }

  template <typename Selector>
  static bool
    write(writer<Selector> *output, compat::string_view value, unsigned) {
    if (!utf8(value))
      return output->fail("invalid UTF-8 text");
    head(&output->bytes, 3, value.size());
    output->bytes.insert(output->bytes.end(), value.begin(), value.end());
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &, reader *input, std::string *value) {
    unsigned major = 0;
    std::uint64_t length = 0;
    if (!input->head(&major, &length))
      return false;
    if (3 != major || length > input->source.size() - input->position)
      return input->fail("expected a complete text string");
    if (!utf8(input->source.subspan(input->position,
          static_cast<std::size_t>(length))))
      return input->fail("invalid UTF-8 text");
    value->resize(static_cast<std::size_t>(length));
    if (length)
      std::memcpy(&(*value)[0],
        input->source.data() + input->position,
        value->size());
    input->position += static_cast<std::size_t>(length);
    return true;
  }
};

template <typename Value>
struct codec<Value, compat::enable_if_t<traits::is_byte_array<Value>::value>> {
  template <typename Schema>
  static std::string schema(Schema &) {
    return byte_string(omni::type_t<Value>{});
  }

  template <typename Buffer>
  static std::string byte_string(omni::type_t<Buffer>) {
    return "bstr";
  }

  template <typename Byte, std::size_t Size>
  static std::string byte_string(omni::type_t<std::array<Byte, Size>>) {
    return "bstr .size " + std::to_string(Size);
  }

  template <typename Selector>
  static bool write(writer<Selector> *output, const Value &value, unsigned) {
    head(&output->bytes, 2, value.size());
    if (value.size()) {
      const auto offset = output->bytes.size();
      output->bytes.resize(offset + value.size());
      std::memcpy(output->bytes.data() + offset, value.data(), value.size());
    }
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &, reader *input, Value *value) {
    unsigned major = 0;
    std::uint64_t length = 0;
    if (!input->head(&major, &length))
      return false;
    if (2 != major || length > input->source.size() - input->position)
      return input->fail("expected a complete byte string");
    const auto size = static_cast<std::size_t>(length);
    if (!adapt::try_resize_buffer(value, size))
      return input->fail("CBOR byte string length " + std::to_string(size)
        + " does not match array size " + std::to_string(value->size()));
    if (size)
      std::memcpy(value->data(), input->source.data() + input->position, size);
    input->position += size;
    return true;
  }
};

template <typename Value>
struct codec<compat::optional<Value>> {
  template <typename Schema>
  static std::string schema(Schema &context) {
    return codec<Value>::schema(context) + " / null";
  }

  template <typename Selector>
  static bool write(writer<Selector> *output,
    const compat::optional<Value> &value,
    unsigned depth) {
    if (value)
      return codec<Value>::write(output, *value, depth);
    output->bytes.push_back(0xf6);
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &selector,
    reader *input,
    compat::optional<Value> *value) {
    if (input->position < input->source.size()
      && 0xf6 == static_cast<unsigned char>(input->source[input->position])) {
      ++input->position;
      *value = compat::nullopt;
      return true;
    }
    Value result{};
    if (!codec<Value>::read(selector, input, &result))
      return false;
    *value = std::move(result);
    return true;
  }
};

template <typename Value>
struct codec<std::vector<Value>,
  compat::enable_if_t<!traits::is_byte_array<std::vector<Value>>::value>> {
  template <typename Schema>
  static std::string schema(Schema &context) {
    return "[* " + codec<Value>::schema(context) + "]";
  }

  template <typename Selector>
  static bool write(writer<Selector> *output,
    const std::vector<Value> &values,
    unsigned depth) {
    if (nesting_limit <= depth)
      return output->fail("CBOR nesting exceeds 64 levels");
    head(&output->bytes, 4, values.size());
    for (const auto &value : values) {
      if (!codec<Value>::write(output, value, depth + 1))
        return false;
    }
    return true;
  }

  template <typename Selector>
  static bool
    read(const Selector &selector, reader *input, std::vector<Value> *values) {
    unsigned major = 0;
    std::uint64_t size = 0;
    if (!input->head(&major, &size))
      return false;
    if (4 != major || size > input->source.size() - input->position)
      return input->fail("expected a complete array");
    if (nesting_limit <= input->depth)
      return input->fail("CBOR nesting exceeds 64 levels");
    values->clear();
    ++input->depth;
    for (std::uint64_t index = 0; index < size; ++index) {
      Value value{};
      if (!codec<Value>::read(selector, input, &value))
        return false;
      values->push_back(std::move(value));
    }
    --input->depth;
    return true;
  }
};

template <typename Key, typename Value>
struct codec<std::map<Key, Value>> {
  // NaNs break key ordering, and record keys cannot undergo in-place
  // validation.
  static_assert(std::is_integral<Key>::value || std::is_enum<Key>::value
      || std::is_same<Key, std::string>::value,
    "CBOR map keys must be integers, enums, or UTF-8 strings");

  template <typename Schema>
  static std::string schema(Schema &context) {
    return "{* (" + codec<Key>::schema(context) + ") => "
      + codec<Value>::schema(context) + "}";
  }

  template <typename Selector>
  static bool write(writer<Selector> *output,
    const std::map<Key, Value> &values,
    unsigned depth) {
    if (nesting_limit <= depth)
      return output->fail("CBOR nesting exceeds 64 levels");
    head(&output->bytes, 5, values.size());
    for (const auto &entry : values) {
      if (!codec<Key>::write(output, entry.first, depth + 1)
        || !codec<Value>::write(output, entry.second, depth + 1))
        return false;
    }
    return true;
  }

  template <typename Selector>
  static bool read(const Selector &selector,
    reader *input,
    std::map<Key, Value> *values) {
    unsigned major = 0;
    std::uint64_t size = 0;
    if (!input->head(&major, &size))
      return false;
    if (5 != major || size > (input->source.size() - input->position) / 2)
      return input->fail("expected a complete map");
    if (nesting_limit <= input->depth)
      return input->fail("CBOR nesting exceeds 64 levels");
    values->clear();
    ++input->depth;
    for (std::uint64_t index = 0; index < size; ++index) {
      Key key{};
      Value value{};
      if (!codec<Key>::read(selector, input, &key)
        || !codec<Value>::read(selector, input, &value))
        return false;
      (*values)[std::move(key)] = std::move(value);
    }
    --input->depth;
    return true;
  }
};

// C++11 named visitors retain typed bindings without generic lambdas.
constexpr bool keep_nulls(compat::monostate) {
  return true;
}

constexpr bool keep_nulls(bool keep) {
  return keep;
}

template <typename T>
bool absent(const T &) {
  return false;
}

template <typename T>
bool absent(const compat::optional<T> &v) {
  return !v;
}

// A definite-length map must count omitted optionals before emitting its
// header.
struct count_present {
  template <typename Record, typename Meta>
  std::size_t operator()(std::size_t n,
    omni::data_member_binding_t<Record, Meta> field) const {
    return n + !absent(field.value());
  }
};

template <typename Selector, typename Policy>
struct write_field {
  writer<Selector> *output;
  unsigned depth;
  const Policy &policy;

  template <typename Record, typename Meta>
  auto operator()(compat::monostate,
    omni::data_member_binding_t<Record, Meta> field) const
    -> compat::expected<compat::monostate, std::string> {
    if (!keep_nulls(this->policy.keep_nulls) && absent(field.value()))
      return compat::monostate{};
    if (!codec<std::string>::write(this->output,
          mapping::resolve_name(this->policy.name_overrides, field.name()),
          this->depth)
      || !codec<compat::remove_cv_t<typename omni::data_member_meta_t<
        Meta>::type>>::write(this->output, field.value(), this->depth))
      return compat::unexpected<std::string>{this->output->error};
    return compat::monostate{};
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
    return compat::unexpected<std::string>{std::string{field.name()}
      + ": value " + describe(value) + " is truncated to "
      + describe(field.value())};
  }
  return compat::monostate{};
}

template <typename Groups, std::size_t Size>
struct apply_default {
  const Groups &groups;
  const std::array<compat::string_view, Size> &names;
  const std::array<compat::optional<std::string>, Size> &spellings;

  template <typename Record, typename Meta>
  auto operator()(compat::monostate,
    omni::data_member_binding_t<Record, Meta> field) const
    -> compat::expected<compat::monostate, std::string> {
    using field_meta = omni::data_member_meta_t<Meta>;
    if (!mapping::reflected_scope::detail::valid_field_defaults<field_meta>(
          this->groups,
          compat::make_index_sequence<std::tuple_size<Groups>::value>{}))
      return compat::unexpected<std::string>{
        std::string{field.name()} + ": invalid default producer"};
    const auto index =
      std::find(this->names.begin(),
        this->names.end(),
        compat::string_view{field.name()})
      - this->names.begin();
    if (!this->spellings[index]) {
      compat::optional<typename field_meta::type> replacement;
      mapping::reflected_scope::detail::record_field_default<field_meta>
        configured{&replacement, false};
      this->groups | omni::fn::each(std::ref(configured));
      if (configured.found)
        return store_field(field, std::move(*replacement));
    }
    return compat::monostate{};
  }
};

template <typename Selector, typename Overrides, std::size_t Size>
struct read_field {
  const Selector &selector;
  reader *input;
  const Overrides &overrides;
  compat::optional<compat::string_view> alias;
  const std::string &spelling;
  const std::array<compat::string_view, Size> &names;
  std::array<compat::optional<std::string>, Size> *spellings;

  template <typename Record, typename Meta>
  auto operator()(bool found,
    omni::data_member_binding_t<Record, Meta> field) const
    -> compat::expected<bool, std::string> {
    if (found
      || (this->alias
          ? *this->alias != field.name()
          : mapping::resolve_name(this->overrides, field.name())
            != compat::string_view{this->spelling}))
      return found;
    const auto index = static_cast<std::size_t>(
      std::find(this->names.begin(),
        this->names.end(),
        compat::string_view{field.name()})
      - this->names.begin());
    auto &previous = (*this->spellings)[index];
    if (previous && *previous != this->spelling)
      return compat::unexpected<std::string>{
        "conflicting CBOR field spellings"};
    previous = this->spelling;
    return read(field);
  }

  // A selected read-only member is a known key. Avoid instantiating a
  // decoder and setter for a value the reader cannot replace.
  OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Meta),
    (!omni::fn::is_assignable_t<
      omni::data_member_binding_t<Record, Meta>>::value))
  auto read(omni::data_member_binding_t<Record, Meta>) const
    -> compat::expected<bool, std::string> {
    if (!this->input->skip())
      return compat::unexpected<std::string>{this->input->error};
    return true;
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Meta),
    (omni::fn::is_assignable_t<
      omni::data_member_binding_t<Record, Meta>>::value))
  auto read(omni::data_member_binding_t<Record, Meta> field) const
    -> compat::expected<bool, std::string> {
    // Each occurrence is a replacement value. Reusing field.ref() would merge
    // duplicate nested records and retain members from an overwritten value.
    using value_type = typename omni::data_member_meta_t<Meta>::type;
    value_type value{};
    if (!codec<value_type>::read(this->selector, this->input, &value))
      return compat::unexpected<std::string>{this->input->error};
    return store_field(field, std::move(value))
      .transform(omni::fn::constant(true));
  }
};

template <typename Value>
struct record_codec {
  template <typename Schema>
  static std::string schema(Schema &context) {
    return context.record(omni::type_t<Value>{});
  }

  template <typename Selector>
  static bool
    write(writer<Selector> *output, const Value &value, unsigned depth) {
    static_assert(!omni::meta_for<Value>::is_union(),
      "CBOR mapping does not support unions");
    if (nesting_limit <= depth)
      return output->fail("CBOR nesting exceeds 64 levels");
    const auto policy =
      compat::invoke(output->select_policy, omni::type_t<Value>{});
    static_assert(mapping::is_record_policy<decltype(policy)>::value,
      "CBOR select_policy returns mapping::record_policy_t");
    const auto names = compat::apply(field_names{},
      omni::meta_for<Value>::accessible_data_members()
        | omni::fn::filter(
          omni::fn::is_non_static && omni::fn::is_non_functional));
    if (!mapping::valid_record_policy(names, policy))
      return output->fail("invalid record policy names");
    const auto binding = omni::meta_for<Value>::bind(value);
    const auto fields = binding.accessible_data_members()
      | omni::fn::filter(omni::fn::is_non_static && omni::fn::is_non_functional)
      | omni::fn::filter(policy.filter_fields);
    head(&output->bytes,
      5,
      keep_nulls(policy.keep_nulls)
        ? std::tuple_size<decltype(fields)>::value
        : omni::fn::foldl(count_present{}, std::size_t{}, fields));
    return bool(omni::fn::try_fold(
      write_field<Selector, decltype(policy)>{output, depth + 1, policy},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      fields));
  }

  template <typename Selector>
  static bool read(const Selector &selector, reader *input, Value *value) {
    static_assert(!omni::meta_for<Value>::is_union(),
      "CBOR mapping does not support unions");
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    static_assert(mapping::is_record_policy<decltype(policy)>::value,
      "CBOR select_policy returns mapping::record_policy_t");
    const auto names = compat::apply(field_names{},
      omni::meta_for<Value>::accessible_data_members()
        | omni::fn::filter(
          omni::fn::is_non_static && omni::fn::is_non_functional));
    if (!mapping::valid_record_policy(names, policy))
      return input->fail("invalid record policy names");
    unsigned major = 0;
    std::uint64_t size = 0;
    if (!input->head(&major, &size))
      return false;
    if (5 != major || size > (input->source.size() - input->position) / 2)
      return input->fail("expected a complete record map");
    if (nesting_limit <= input->depth)
      return input->fail("CBOR nesting exceeds 64 levels");
    const auto binding = omni::meta_for<Value>::bind(*value);
    const auto fields = binding.accessible_data_members()
      | omni::fn::filter(omni::fn::is_non_static && omni::fn::is_non_functional)
      | omni::fn::filter(policy.filter_fields);
    // The first recognized spelling distinguishes duplicate identical keys
    // from conflicting canonical/alias keys without giving map order priority.
    std::array<compat::optional<std::string>,
      std::tuple_size<decltype(names)>::value>
      spellings{};
    ++input->depth;
    for (std::uint64_t index = 0; index < size; ++index) {
      std::string name;
      if (!codec<std::string>::read(selector, input, &name))
        return false;
      const auto found = omni::fn::try_fold(
        read_field<Selector,
          decltype(policy.name_overrides),
          std::tuple_size<decltype(names)>::value>{selector,
          input,
          policy.name_overrides,
          mapping::resolve_alias(policy.aliases_by_name, name),
          name,
          names,
          &spellings},
        compat::expected<bool, std::string>{false},
        fields);
      if (!found)
        return input->fail(found.error());
      if (!*found) {
        if (input->unknown_fields == unknown_policy::reject)
          return input->fail("unknown CBOR field '" + name + "' in "
            + omni::meta_for<Value>::qualified_type_name());
        if (!input->skip())
          return false;
      }
    }
    --input->depth;
    if (std::tuple_size<decltype(policy.defaults_by_name)>::value) {
      const auto result = omni::fn::try_fold(
        apply_default<decltype(policy.defaults_by_name),
          std::tuple_size<decltype(names)>::value>{policy.defaults_by_name,
          names,
          spellings},
        compat::expected<compat::monostate, std::string>{compat::monostate{}},
        fields | omni::fn::filter(omni::fn::is_assignable));
      if (!result)
        return input->fail(result.error());
    }
    return true;
  }
};

// Validation sees only surviving values, after structural/type decoding has
// completed. Earlier invalid wire values still fail during decoding.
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

template <typename Value>
struct validate_value<Value,
  compat::enable_if_t<traits::is_byte_array<Value>::value>>:
    scalar_validation<Value> {};

template <typename Value, typename Allocator>
struct validate_value<std::vector<Value, Allocator>,
  compat::enable_if_t<
    !traits::is_byte_array<std::vector<Value, Allocator>>::value>> {
  template <typename Selector>
  static auto apply(const Selector &selector,
    std::vector<Value, Allocator> *values)
    -> compat::expected<compat::monostate, std::string> {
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

inline std::string validation_error(compat::string_view name,
  fn::expect::error error) {
  const std::string field{name.data(), name.size()};
  switch (error) {
  case fn::expect::error::min:
    return field + ": below minimum";
  case fn::expect::error::max:
    return field + ": above maximum";
  case fn::expect::error::gt:
    return field + ": must exceed lower bound";
  case fn::expect::error::lt:
    return field + ": must be below upper bound";
  case fn::expect::error::negated:
    return field + ": matched excluded value";
  }
  return field + ": unknown expectation";
}

inline std::string validation_error(compat::string_view,
  compat::string_view error) {
  return error.empty()
    ? std::string{}
    : std::string{error.data(), error.size()};
}

template <bool AcceptsValue>
struct validate_with_case;

template <>
struct validate_with_case<false> {
  template <typename Check, typename Value>
  auto operator()(const Check &, Value *, compat::string_view name) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::unexpected<std::string>{
      std::string{name.data(), name.size()} + ": validator rejects this type"};
  }
};

template <>
struct validate_with_case<true> {
  template <typename Check, typename Value>
  auto
    operator()(const Check &check, Value *value, compat::string_view name) const
    -> compat::expected<compat::monostate, std::string> {
    auto checked = compat::invoke(check, std::move(*value));
    static_assert(traits::is_expected_like<decltype(checked)>::value,
      "CBOR validators return expected<T, Error>");
    // Third-party expected-like results need not expose transform_error.
    if (!checked)
      return compat::unexpected<std::string>{
        validation_error(name, checked.error())};
    *value = std::move(*checked);
    return compat::monostate{};
  }
};

template <typename Meta>
struct validate_group {
  using Field = omni::data_member_meta_t<Meta>;
  typename Field::type *value;

  // Select typed keys before instantiating a generic validator for unrelated
  // fields.
  template <typename Group>
  auto selected(const Group &, std::false_type) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }

  template <typename Group>
  auto selected(const Group &group, std::true_type) const
    -> compat::expected<compat::monostate, std::string> {
    return validate_with_case<is_validator_for<decltype(std::get<1>(group)),
      typename Field::type>::value>{}(std::get<1>(group),
      this->value,
      Field::name());
  }

  template <typename Group>
  auto select(const Group &group, std::true_type) const
    -> compat::expected<compat::monostate, std::string> {
    using key_type = typename std::tuple_element<0, Group>::type;
    return this->selected(group,
      compat::bool_constant<key_type::equals(Field::name())>{});
  }

  template <typename Group>
  auto select(const Group &group, std::false_type) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::string_view{std::get<0>(group)}
        == compat::string_view{Field::name()}
      ? this->selected(group, std::true_type{})
      : compat::expected<compat::monostate, std::string>{compat::monostate{}};
  }

  template <typename Group>
  auto operator()(compat::monostate, const Group &group) const
    -> compat::expected<compat::monostate, std::string> {
    return this->select(group,
      traits::is_static_string<typename std::tuple_element<0, Group>::type>{});
  }
};

template <typename Selector, typename Groups>
struct validate_field {
  const Selector &selector;
  const Groups &groups;

  template <typename Record, typename Meta>
  auto operator()(compat::monostate,
    omni::data_member_binding_t<Record, Meta> field) const
    -> compat::expected<compat::monostate, std::string> {
    using value_type = typename omni::data_member_meta_t<Meta>::type;
    value_type value = std::move(field).value();
    const auto nested =
      validate_value<value_type>::apply(this->selector, std::addressof(value));
    if (!nested)
      return nested;
    const auto checked = omni::fn::try_fold(
      validate_group<Meta>{std::addressof(value)},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      this->groups);
    if (!checked)
      return checked;
    field.set_value(std::move(value));
    return compat::monostate{};
  }
};

template <typename Value>
struct record_validation {
  template <typename Selector>
  static auto apply(const Selector &selector, Value *value)
    -> compat::expected<compat::monostate, std::string> {
    const auto policy = compat::invoke(selector, omni::type_t<Value>{});
    const auto names = compat::apply(field_names{},
      omni::meta_for<Value>::accessible_data_members()
        | omni::fn::filter(
          omni::fn::is_non_static && omni::fn::is_non_functional));
    if (!mapping::valid_record_policy(names, policy))
      return compat::unexpected<std::string>{"invalid record policy names"};
    const auto binding = omni::meta_for<Value>::bind(*value);
    const auto checked = omni::fn::try_fold(
      validate_field<Selector, decltype(policy.validate_fields)>{selector,
        policy.validate_fields},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      binding.accessible_data_members()
        | omni::fn::filter(
          omni::fn::is_non_static && omni::fn::is_non_functional)
        | omni::fn::filter(policy.filter_fields)
        | omni::fn::filter(omni::fn::is_assignable));
    if (!checked)
      return checked;
    return finish(policy.finalize, value);
  }

  static auto finish(const omni::fn::identity &, Value *)
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }

  template <typename Finalize>
  static auto finish(const Finalize &finalize, Value *value)
    -> compat::expected<compat::monostate, std::string> {
    return validate_with_case<
      is_validator_for<const Finalize &, Value>::value>{}(finalize,
      value,
      omni::meta_for<Value>::qualified_type_name());
  }
};

template <typename Value, typename Selector>
struct serialize_record {
  const Value &value;
  const Selector &selector;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<std::vector<std::uint8_t>, std::string> {
    writer<Selector> output{this->selector, {}, {}};
    if (!codec<Value>::write(&output, this->value, 0))
      return compat::unexpected<std::string>{std::move(output.error)};
    return std::move(output.bytes);
  }
};

template <typename Value, typename Selector>
struct deserialize_record {
  compat::span<const compat::byte> source;
  unknown_policy unknown_fields;
  const Selector &selector;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<Value, std::string> {
    Value value{};
    reader input{this->source, this->unknown_fields, 0, 0, {}};
    if (!codec<Value>::read(this->selector, &input, &value))
      return compat::unexpected<std::string>{std::move(input.error)};
    if (input.position != input.source.size())
      return compat::unexpected<std::string>{"trailing CBOR data"};
    return validate_value<Value>::apply(this->selector, &value)
      .transform([&value](compat::monostate) { return std::move(value); });
  }
};

} // namespace detail
} // namespace reflected_scope

template <typename SelectPolicy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Value), (std::is_class<Value>::value))
auto serialize_t<SelectPolicy>::operator()(const Value &value) const
  -> compat::expected<std::vector<std::uint8_t>, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::serialize_record<Value, SelectPolicy>{value,
      this->select_policy},
    omni::type_t<Value>{});
}

template <typename SelectPolicy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Value),
  (std::is_class<Value>::value && !std::is_const<Value>::value
    && std::is_default_constructible<Value>::value))
auto deserialize_t<SelectPolicy>::
  operator()(omni::type_t<Value>,
    compat::span<const compat::byte> source,
    unknown_policy unknown_fields) const
  -> compat::expected<Value, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::deserialize_record<Value, SelectPolicy>{source,
      unknown_fields,
      this->select_policy},
    omni::type_t<Value>{});
}

} // namespace cbor
} // namespace omni
