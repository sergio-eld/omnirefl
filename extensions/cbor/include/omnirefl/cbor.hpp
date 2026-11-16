// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

/** CBOR serialization for reflected records and their nested values.
 * The default decoder accepts one definite-length CBOR record map, reporting
 * failures through expected. Encoding preserves floating-point width and
 * distinguishes UTF-8 text from explicit bytes.
 *
 * Compatible with C++11 and later.
 * Guide: extras/extensions/cbor/guide/main.cpp.
 */

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/functional.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace omni {
namespace cbor {

/// Explicit binary data; std::string maps to UTF-8 text instead.
struct bytes {
  std::string value;
};

namespace detail {

constexpr unsigned nesting_limit = 64;

inline bool utf8(const char *data, std::size_t size) {
  for (std::size_t index = 0; index < size;) {
    const auto first = static_cast<unsigned char>(data[index++]);
    if (0x80 > first)
      continue;
    const unsigned count = 0xc2 <= first && 0xdf >= first ? 1
      : 0xe0 <= first && 0xef >= first                    ? 2
      : 0xf0 <= first && 0xf4 >= first                    ? 3
                                                          : 0;
    if (!count || count > size - index)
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

inline void head(std::string *output, unsigned major, std::uint64_t value) {
  if (24 > value) {
    output->push_back(static_cast<char>((major << 5) | value));
    return;
  }
  const unsigned width = 0xff >= value ? 1
    : 0xffff >= value                  ? 2
    : 0xffffffffULL >= value           ? 4
                                       : 8;
  output->push_back(static_cast<char>((major << 5)
    | (1 == width    ? 24
        : 2 == width ? 25
        : 4 == width ? 26
                     : 27)));
  for (unsigned offset = width; offset; --offset)
    output->push_back(static_cast<char>(value >> (8 * (offset - 1))));
}

struct reader {
  compat::string_view source;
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
    const auto byte = static_cast<unsigned char>(
      this->source.data()[this->position++]);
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
      *argument =
        (*argument << 8) | static_cast<unsigned char>(
          this->source.data()[this->position++]);
    return !(7 == *major && 24 == additional && 32 > *argument)
      || this->fail("invalid CBOR simple value");
  }

  bool skip() {
    if (nesting_limit <= this->depth)
      return this->fail("CBOR nesting exceeds 64 levels");
    unsigned major = 0;
    std::uint64_t argument = 0;
    if (!this->head(&major, &argument))
      return false;
    if (2 == major || 3 == major) {
      if (argument > this->source.size() - this->position)
        return this->fail("truncated CBOR string");
      if (3 == major
        && !utf8(this->source.data() + this->position,
          static_cast<std::size_t>(argument)))
        return this->fail("invalid UTF-8 text");
      this->position += static_cast<std::size_t>(argument);
      return true;
    }
    if (4 == major || 5 == major || 6 == major) {
      if (6 != major
        && argument > (this->source.size() - this->position)
          / (5 == major ? 2 : 1))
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

template <typename Value, typename = void>
struct codec;

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_integral<Value>::value
    && !std::is_same<bool, Value>::value>::type> {
  static bool write(std::string *output, Value value, unsigned) {
    const bool negative = std::is_signed<Value>::value && 0 > value;
    head(output,
      negative ? 1 : 0,
      negative ? static_cast<std::uint64_t>(-(value + 1))
               : static_cast<std::uint64_t>(value));
    return true;
  }

  static bool read(reader *input, Value *value) {
    unsigned major = 0;
    std::uint64_t argument = 0;
    if (!input->head(&major, &argument))
      return false;
    if (1 < major || (1 == major && !std::is_signed<Value>::value)
      || argument
        > static_cast<std::uint64_t>((std::numeric_limits<Value>::max)()))
      return input->fail("expected an integer within the field's range");
    *value = 1 == major ? static_cast<Value>(-1 - static_cast<Value>(argument))
                        : static_cast<Value>(argument);
    return true;
  }
};

template <>
struct codec<bool> {
  static bool write(std::string *output, bool value, unsigned) {
    output->push_back(value ? '\xf5' : '\xf4');
    return true;
  }
  static bool read(reader *input, bool *value) {
    if (input->position == input->source.size())
      return input->fail("truncated boolean");
    const auto tag = static_cast<unsigned char>(
      input->source.data()[input->position++]);
    if (0xf4 != tag && 0xf5 != tag)
      return input->fail("expected a boolean");
    *value = 0xf5 == tag;
    return true;
  }
};

template <typename Value>
struct codec<Value, typename std::enable_if<std::is_enum<Value>::value>::type> {
  using underlying = typename std::underlying_type<Value>::type;
  static bool write(std::string *output, Value value, unsigned depth) {
    return codec<underlying>::write(output,
      static_cast<underlying>(value),
      depth);
  }
  static bool read(reader *input, Value *value) {
    underlying number{};
    if (!codec<underlying>::read(input, &number))
      return false;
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

  static bool write(std::string *output, Value value, unsigned) {
    using bits = typename std::conditional<4 == sizeof(Value),
      std::uint32_t,
      std::uint64_t>::type;
    bits raw = 0;
    std::memcpy(&raw, &value, sizeof(Value));
    output->push_back(4 == sizeof(Value) ? '\xfa' : '\xfb');
    for (unsigned offset = sizeof(Value); offset; --offset)
      output->push_back(static_cast<char>(raw >> (8 * (offset - 1))));
    return true;
  }

  static bool read(reader *input, Value *value) {
    if (input->position == input->source.size())
      return input->fail("truncated floating-point value");
    const auto tag = static_cast<unsigned char>(
      input->source.data()[input->position]);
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
  static bool write(std::string *output, const std::string &value, unsigned) {
    if (!utf8(value.data(), value.size()))
      return false;
    head(output, 3, value.size());
    output->append(value);
    return true;
  }
  static bool read(reader *input, std::string *value) {
    unsigned major = 0;
    std::uint64_t length = 0;
    if (!input->head(&major, &length))
      return false;
    if (3 != major || length > input->source.size() - input->position)
      return input->fail("expected a complete text string");
    if (!utf8(input->source.data() + input->position,
      static_cast<std::size_t>(length)))
      return input->fail("invalid UTF-8 text");
    value->assign(input->source.data() + input->position,
      static_cast<std::size_t>(length));
    input->position += static_cast<std::size_t>(length);
    return true;
  }
};

template <>
struct codec<bytes> {
  static bool write(std::string *output, const bytes &value, unsigned) {
    head(output, 2, value.value.size());
    output->append(value.value);
    return true;
  }
  static bool read(reader *input, bytes *value) {
    unsigned major = 0;
    std::uint64_t length = 0;
    if (!input->head(&major, &length))
      return false;
    if (2 != major || length > input->source.size() - input->position)
      return input->fail("expected a complete byte string");
    value->value.assign(input->source.data() + input->position,
      static_cast<std::size_t>(length));
    input->position += static_cast<std::size_t>(length);
    return true;
  }
};

template <typename Value>
struct codec<compat::optional<Value>> {
  static bool write(std::string *output,
    const compat::optional<Value> &value,
    unsigned depth) {
    if (value)
      return codec<Value>::write(output, *value, depth);
    output->push_back('\xf6');
    return true;
  }
  static bool read(reader *input, compat::optional<Value> *value) {
    if (input->position < input->source.size()
      && 0xf6 == static_cast<unsigned char>(
        input->source.data()[input->position])) {
      ++input->position;
      *value = compat::nullopt;
      return true;
    }
    Value result{};
    if (!codec<Value>::read(input, &result))
      return false;
    *value = std::move(result);
    return true;
  }
};

template <typename Value>
struct codec<std::vector<Value>> {
  static bool write(std::string *output,
    const std::vector<Value> &values,
    unsigned depth) {
    if (nesting_limit <= depth)
      return false;
    head(output, 4, values.size());
    for (const auto &value : values) {
      if (!codec<Value>::write(output, value, depth + 1))
        return false;
    }
    return true;
  }
  static bool read(reader *input, std::vector<Value> *values) {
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
      if (!codec<Value>::read(input, &value))
        return false;
      values->push_back(std::move(value));
    }
    --input->depth;
    return true;
  }
};

template <typename Key, typename Value>
struct codec<std::map<Key, Value>> {
  static bool write(std::string *output,
    const std::map<Key, Value> &values,
    unsigned depth) {
    if (nesting_limit <= depth)
      return false;
    head(output, 5, values.size());
    for (const auto &entry : values) {
      if (!codec<Key>::write(output, entry.first, depth + 1)
        || !codec<Value>::write(output, entry.second, depth + 1))
        return false;
    }
    return true;
  }
  static bool read(reader *input, std::map<Key, Value> *values) {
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
      if (!codec<Key>::read(input, &key) || !codec<Value>::read(input, &value))
        return false;
      (*values)[std::move(key)] = std::move(value);
    }
    --input->depth;
    return true;
  }
};

// C++11 compat for generic capturing lambdas traversing bound record fields.
struct cpp11_write_fields {
  std::string &output;
  unsigned depth;
  bool &valid;

  template <typename Field>
  void operator()(Field field) const {
    if (this->valid)
      this->valid = codec<std::string>::write(
        &this->output, field.name(), this->depth)
        && codec<typename Field::type>::write(
          &this->output, field.value(), this->depth);
  }
};

template <typename Field>
typename std::enable_if<Field::has_reference_access(), bool>::type
  read_bound(reader *input, Field field) {
  return codec<typename Field::type>::read(input, &field.ref());
}

template <typename Field>
typename std::enable_if<!Field::has_reference_access(), bool>::type
  read_bound(reader *input, Field field) {
  typename Field::type value{};
  if (!codec<typename Field::type>::read(input, &value))
    return false;
  field.set_value(value);
  return field.value() == value || input->fail("value does not fit the field");
}

struct cpp11_read_field {
  reader &input;
  const std::string &name;
  bool &found;
  bool &valid;

  template <typename Field>
  void operator()(Field field) const {
    if (this->name == field.name()) {
      this->found = true;
      this->valid = read_bound(&this->input, field);
    }
  }
};

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_class<Value>::value
    && !std::is_same<std::string, Value>::value
    && !std::is_same<bytes, Value>::value
    && !omni::traits::is<std::vector, Value>()
    && !omni::traits::is<std::map, Value>()
    && !omni::traits::is<compat::optional, Value>()>::type> {
  static bool write(std::string *output, const Value &value, unsigned depth) {
    static_assert(!omni::meta_for<Value>::is_union(),
      "CBOR mapping does not support unions");
    if (nesting_limit <= depth)
      return false;
    const auto binding = omni::meta_for<Value>::bind(value);
    const auto fields = binding.accessible_data_members()
      | omni::fn::filter<omni::fn::non_static>();
    head(output, 5, std::tuple_size<decltype(fields)>::value);
    bool valid = true;
    fields | omni::fn::each(cpp11_write_fields{*output, depth + 1, valid});
    return valid;
  }
  static bool read(reader *input, Value *value) {
    static_assert(!omni::meta_for<Value>::is_union(),
      "CBOR mapping does not support unions");
    unsigned major = 0;
    std::uint64_t size = 0;
    if (!input->head(&major, &size))
      return false;
    if (5 != major || size > (input->source.size() - input->position) / 2)
      return input->fail("expected a complete record map");
    if (nesting_limit <= input->depth)
      return input->fail("CBOR nesting exceeds 64 levels");
    const auto binding = omni::meta_for<Value>::bind(*value);
    ++input->depth;
    for (std::uint64_t index = 0; index < size; ++index) {
      std::string name;
      if (!codec<std::string>::read(input, &name))
        return false;
      bool found = false;
      bool valid = true;
      binding.accessible_data_members()
        | omni::fn::filter<omni::fn::non_static>()
        | omni::fn::each(cpp11_read_field{*input, name, found, valid});
      if (!valid || (!found && !input->skip()))
        return false;
    }
    --input->depth;
    return true;
  }
};

template <typename Value>
struct cpp11_serialize {
  const Value &value;

  template <typename _M>
  compat::expected<std::string, std::string> operator()(
    omni::record_meta_t<_M>) const {
    std::string output;
    return codec<Value>::write(&output, this->value, 0)
      ? compat::expected<std::string, std::string>{std::move(output)}
      : compat::expected<std::string, std::string>{
          compat::unexpected<std::string>{
            "invalid UTF-8 text or CBOR nesting exceeds 64 levels"}};
  }
};

template <typename Value>
struct cpp11_deserialize {
  const std::string &bytes;

  template <typename _M>
  compat::expected<Value, std::string> operator()(
    omni::record_meta_t<_M>) const {
    Value value{};
    reader input{
      /*source=*/{this->bytes.data(), this->bytes.size()},
      /*position=*/0,
      /*depth=*/0,
      /*error=*/{},
    };
    const bool valid = codec<Value>::read(&input, &value);
    return valid && input.position == input.source.size()
      ? compat::expected<Value, std::string>{std::move(value)}
      : compat::expected<Value, std::string>{compat::unexpected<std::string>{
          valid ? "trailing CBOR data" : std::move(input.error)}};
  }
};

} // namespace detail
} // namespace reflected_scope

namespace core {

/**
 * Encode records as maps keyed by field name. Supports arithmetic, enum values,
 * UTF-8 strings, explicit bytes, optional values, nested records, vectors and
 * maps. Proof of concept: definite-length items, no semantic tags or custom
 * mappings. Floating-point output preserves the C++ width; it is not canonical
 * CBOR.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Value), (std::is_class<Value>::value))
auto serialize(const Value &value)
  -> compat::expected<std::string, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::cpp11_serialize<Value>{/*value=*/value},
    omni::type_t<Value>{});
}

/** Decode one CBOR record, rejecting trailing data and invalid UTF-8. Omitted
 * fields retain Value{} defaults, duplicate keys keep the last value, and
 * unknown record fields are skipped. Containers and nesting are checked before
 * reading.
 */
OMNI_CONSTRAINED_TEMPLATE((typename Value),
  (std::is_class<Value>::value && !std::is_const<Value>::value
    && std::is_default_constructible<Value>::value))
auto deserialize(omni::type_t<Value> type, const std::string &bytes)
  -> compat::expected<Value, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::cpp11_deserialize<Value>{/*bytes=*/bytes}, type);
}

} // namespace core

/** (QoL) Default CBOR encoder callable for higher-order composition.
 * Unlike the core function template, this object can be passed directly to
 * generic algorithms without a forwarding lambda. */
struct serialize_t {
  template <typename Value>
  auto operator()(const Value &value) const
    -> decltype(core::serialize(value)) {
    return core::serialize(value);
  }
};

constexpr serialize_t serialize{};

/** (QoL) Default CBOR decoder callable for higher-order composition.
 * A type tag selects the destination record. This object can be bound or passed
 * to generic algorithms without naming a function-template specialization. */
struct deserialize_t {
  template <typename Value>
  auto operator()(omni::type_t<Value> type, const std::string &source) const
    -> decltype(core::deserialize(type, source)) {
    return core::deserialize(type, source);
  }
};

constexpr deserialize_t deserialize{};

} // namespace cbor
} // namespace omni

#if defined(OMNI_TOOL_RUN)
// TU-wide: compatibility wrappers expose value_type/error_type dependencies;
// the mapper does not use their own record metadata.
// Ad hoc: int supplies template arguments because requests currently take
// types. Primary-template matching also skips every other specialization.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif

// TODO: [high] Define separate decode/encode customization points and their
// diagnostics/state contracts before exposing custom type mappings.
// TODO: [medium] Consider configurable missing, duplicate, and unknown-key
// policies instead of the proof of concept's fixed mapping behavior.
