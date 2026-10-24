// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik
#pragma once

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/functional.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace omni {
namespace protobuf {
namespace detail {

constexpr unsigned nesting_limit = 64;

// Bounded views keep unknown fields and nested messages out of owning buffers.
struct reader {
  const char *data;
  std::size_t size;
  std::size_t position;
  unsigned depth;
  std::string error;

  bool fail(std::string message) {
    if (error.empty())
      error = std::move(message);
    return false;
  }

  bool varint(std::uint64_t *value) {
    *value = 0;
    for (unsigned shift = 0; shift < 70; shift += 7) {
      if (position == size)
        return fail("truncated varint");
      const auto byte = static_cast<unsigned char>(data[position++]);
      if (63 == shift && 1 < byte)
        return fail("varint overflow");
      *value |= static_cast<std::uint64_t>(byte & 0x7f) << shift;
      if (!(byte & 0x80))
        return true;
    }
    return fail("varint overflow");
  }

  bool block(reader *child) {
    std::uint64_t length = 0;
    if (!varint(&length))
      return false;
    if (length > size - position)
      return fail("truncated length-delimited field");
    if (nesting_limit <= depth)
      return fail("message nesting exceeds 64 levels");
    *child = {data + position,
      static_cast<std::size_t>(length),
      0,
      depth + 1,
      {}};
    position += static_cast<std::size_t>(length);
    return true;
  }

  bool skip(unsigned wire) {
    std::uint64_t ignored = 0;
    reader child{};
    if (0 == wire)
      return varint(&ignored);
    if (2 == wire)
      return block(&child);
    const std::size_t width = 1 == wire ? 8 : 5 == wire ? 4 : 0;
    if (!width)
      return fail("unsupported protobuf wire type");
    if (width > size - position)
      return fail("truncated fixed-width field");
    position += width;
    return true;
  }
};

inline void varint(std::string *bytes, std::uint64_t value) {
  do {
    bytes->push_back(
      static_cast<char>((value & 0x7f) | (127 < value ? 0x80 : 0)));
    value >>= 7;
  } while (value);
}

inline void key(std::string *bytes, unsigned number, unsigned wire) {
  varint(bytes, (static_cast<std::uint64_t>(number) << 3) | wire);
}

template <typename Value, typename = void>
struct codec;

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_integral<Value>::value
    || std::is_enum<Value>::value>::type> {
  static constexpr unsigned wire = 0;

  static bool
    write(std::string *bytes, unsigned number, Value value, unsigned) {
    key(bytes, number, wire);
    varint(bytes, static_cast<std::uint64_t>(value));
    return true;
  }

  static bool read(reader *input, unsigned actual_wire, Value *value) {
    std::uint64_t raw = 0;
    if (wire != actual_wire)
      return input->fail("integer has an incompatible wire type");
    if (!input->varint(&raw))
      return false;
    // Protobuf int32/int64 use two's-complement varints, not zig-zag encoding.
    // TODO: Validate C++ integer fields narrower than their declared wire type.
    *value = static_cast<Value>(raw);
    return true;
  }
};

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_floating_point<Value>::value>::type> {
  static_assert(4 == sizeof(Value) || 8 == sizeof(Value),
    "Protobuf supports float and double");
  static_assert(std::numeric_limits<Value>::is_iec559,
    "Protobuf floating-point fields require IEEE 754");
  static constexpr unsigned wire = 4 == sizeof(Value) ? 5 : 1;

  static bool
    write(std::string *bytes, unsigned number, Value value, unsigned) {
    key(bytes, number, wire);
    using bits = typename std::conditional<4 == sizeof(Value),
      std::uint32_t,
      std::uint64_t>::type;
    bits raw = 0;
    std::memcpy(&raw, &value, sizeof(Value));
    for (unsigned shift = 0; shift < 8 * sizeof(Value); shift += 8)
      bytes->push_back(static_cast<char>(raw >> shift));
    return true;
  }

  static bool read(reader *input, unsigned actual_wire, Value *value) {
    if (wire != actual_wire || sizeof(Value) > input->size - input->position)
      return input->fail("invalid fixed-width number");
    using bits = typename std::conditional<4 == sizeof(Value),
      std::uint32_t,
      std::uint64_t>::type;
    bits raw = 0;
    for (unsigned shift = 0; shift < 8 * sizeof(Value); shift += 8)
      raw |= static_cast<bits>(
               static_cast<unsigned char>(input->data[input->position++]))
        << shift;
    std::memcpy(value, &raw, sizeof(Value));
    return true;
  }
};

template <>
struct codec<std::string> {
  static constexpr unsigned wire = 2;

  static bool write(std::string *bytes,
    unsigned number,
    const std::string &value,
    unsigned) {
    key(bytes, number, wire);
    varint(bytes, value.size());
    bytes->append(value);
    return true;
  }

  static bool read(reader *input, unsigned actual_wire, std::string *value) {
    reader text{};
    if (wire != actual_wire)
      return input->fail("string has an incompatible wire type");
    if (!input->block(&text))
      return false;
    value->assign(text.data, text.size);
    return true;
  }
};

template <typename Value>
struct codec<std::vector<Value>> {
  static constexpr unsigned wire = 2;

  static bool write(std::string *bytes,
    unsigned number,
    const std::vector<Value> &values,
    unsigned depth) {
    for (const auto &value : values) {
      if (!codec<Value>::write(bytes, number, value, depth))
        return false;
    }
    return true;
  }

  static bool
    read(reader *input, unsigned actual_wire, std::vector<Value> *values) {
    // Proto3 packs numeric repetitions; ordinary repetitions remain valid too.
    if (2 == actual_wire && 2 != codec<Value>::wire) {
      reader packed{};
      if (!input->block(&packed))
        return false;
      while (packed.position < packed.size) {
        Value value{};
        if (!codec<Value>::read(&packed, codec<Value>::wire, &value))
          return input->fail(std::move(packed.error));
        values->push_back(std::move(value));
      }
      return true;
    }
    Value value{};
    if (!codec<Value>::read(input, actual_wire, &value))
      return false;
    values->push_back(std::move(value));
    return true;
  }
};

template <typename Key, typename Value>
struct codec<std::map<Key, Value>> {
  static constexpr unsigned wire = 2;

  static bool write(std::string *bytes,
    unsigned number,
    const std::map<Key, Value> &values,
    unsigned depth) {
    for (const auto &entry : values) {
      std::string message;
      if (!codec<Key>::write(&message, 1, entry.first, depth + 1)
        || !codec<Value>::write(&message, 2, entry.second, depth + 1))
        return false;
      codec<std::string>::write(bytes, number, message, depth);
    }
    return true;
  }

  static bool
    read(reader *input, unsigned actual_wire, std::map<Key, Value> *values) {
    reader entry{};
    if (wire != actual_wire)
      return input->fail("map has an incompatible wire type");
    if (!input->block(&entry))
      return false;
    Key key_value{};
    Value value{};
    while (entry.position < entry.size) {
      std::uint64_t tag = 0;
      if (!entry.varint(&tag) || !(tag >> 3) || (tag >> 3) > 0x1fffffff)
        return input->fail("invalid map field number");
      const bool valid = 1 == (tag >> 3)
        ? codec<Key>::read(&entry, tag & 7, &key_value)
        : 2 == (tag >> 3) ? codec<Value>::read(&entry, tag & 7, &value)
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

  static bool write(std::string *bytes,
    unsigned number,
    const compat::optional<Value> &value,
    unsigned depth) {
    return !value || codec<Value>::write(bytes, number, *value, depth);
  }

  static bool
    read(reader *input, unsigned actual_wire, compat::optional<Value> *value) {
    if (!*value)
      *value = compat::make_optional<Value>();
    return codec<Value>::read(input, actual_wire, &**value);
  }
};

// C++11 compat for generic capturing lambdas visiting bound record fields.
struct write_fields {
  std::string *bytes;
  unsigned *number;
  unsigned depth;
  bool *valid;

  template <typename Field>
  void operator()(Field field) const {
    const auto index = ++*number;
    if (*valid)
      *valid =
        codec<typename Field::type>::write(bytes, index, field.value(), depth);
  }
};

template <typename Field>
typename std::enable_if<Field::has_reference_access(), bool>::type
  read_bound(reader *input, unsigned wire, Field field) {
  return codec<typename Field::type>::read(input, wire, &field.ref());
}

template <typename Field>
typename std::enable_if<!Field::has_reference_access(), bool>::type
  read_bound(reader *input, unsigned wire, Field field) {
  typename Field::type value{};
  if (!codec<typename Field::type>::read(input, wire, &value))
    return false;
  field.set_value(value);
  return field.value() == value || input->fail("value does not fit the field");
}

struct read_field {
  reader *input;
  unsigned number;
  unsigned wire;
  unsigned *index;
  bool *found;
  bool *valid;

  template <typename Field>
  void operator()(Field field) const {
    if (++*index != number)
      return;
    *found = true;
    *valid = read_bound(input, wire, field);
  }
};

template <typename Value>
struct codec<Value,
  typename std::enable_if<std::is_class<Value>::value
    && !std::is_same<std::string, Value>::value
    && !omni::traits::is<std::vector, Value>()
    && !omni::traits::is<std::map, Value>()
    && !omni::traits::is<compat::optional, Value>()>::type> {
  static constexpr unsigned wire = 2;

  static bool
    write_message(std::string *bytes, const Value &value, unsigned depth) {
    static_assert(!omni::meta_for<Value>::is_union(),
      "Protobuf mapping does not support unions");
    if (nesting_limit <= depth)
      return false;
    unsigned number = 0;
    bool valid = true;
    const auto binding = omni::meta_for<Value>::bind(value);
    binding.accessible_data_members()
      | omni::fn::filter<omni::fn::non_static>()
      | omni::fn::each(write_fields{bytes, &number, depth + 1, &valid});
    return valid;
  }

  static bool write(std::string *bytes,
    unsigned number,
    const Value &value,
    unsigned depth) {
    std::string nested;
    return write_message(&nested, value, depth)
      && codec<std::string>::write(bytes, number, nested, depth);
  }

  static bool read_message(reader *input, Value *value) {
    static_assert(!omni::meta_for<Value>::is_union(),
      "Protobuf mapping does not support unions");
    while (input->position < input->size) {
      std::uint64_t tag = 0;
      if (!input->varint(&tag))
        return false;
      if (!(tag >> 3) || (tag >> 3) > 0x1fffffff)
        return input->fail("invalid protobuf field number");
      unsigned index = 0;
      bool found = false;
      bool valid = true;
      const auto binding = omni::meta_for<Value>::bind(*value);
      binding.accessible_data_members()
        | omni::fn::filter<omni::fn::non_static>()
        | omni::fn::each(read_field{input,
          static_cast<unsigned>(tag >> 3),
          static_cast<unsigned>(tag & 7),
          &index,
          &found,
          &valid});
      if (!valid || (!found && !input->skip(tag & 7)))
        return false;
    }
    return true;
  }

  static bool read(reader *input, unsigned actual_wire, Value *value) {
    reader nested{};
    if (wire != actual_wire)
      return input->fail("message has an incompatible wire type");
    if (!input->block(&nested))
      return false;
    return read_message(&nested, value) || input->fail(std::move(nested.error));
  }
};

// Schema rendering uses the same traversal order as wire numbering.
// TODO: Support stable explicit IDs or a field-name hash with collision checks;
// declaration-order numbering requires care when fields are reordered or
// removed.
inline std::string identifier(std::string text) {
  for (auto &c : text) {
    if (!(('a' <= c && 'z' >= c) || ('A' <= c && 'Z' >= c)
          || ('0' <= c && '9' >= c) || '_' == c))
      c = '_';
  }
  if (text.empty() || ('0' <= text.front() && '9' >= text.front()))
    text.insert(text.begin(), '_');
  return text;
}

template <typename Value, typename = void>
struct schema;

template <typename Value>
struct schema<Value,
  typename std::enable_if<std::is_integral<Value>::value>::type> {
  static std::string name() {
    return std::is_same<bool, Value>::value ? "bool"
      : std::is_signed<Value>::value
      ? (4 >= sizeof(Value) ? "int32" : "int64")
      : (4 >= sizeof(Value) ? "uint32" : "uint64");
  }
  static void define(std::string *, std::set<std::string> *) {}
};

template <typename Value>
struct schema<Value,
  typename std::enable_if<std::is_floating_point<Value>::value>::type> {
  static std::string name() {
    return 4 == sizeof(Value) ? "float" : "double";
  }
  static void define(std::string *, std::set<std::string> *) {}
};

template <>
struct schema<std::string> {
  static std::string name() {
    return "string";
  }
  static void define(std::string *, std::set<std::string> *) {}
};

template <typename Value>
struct schema<Value,
  typename std::enable_if<std::is_enum<Value>::value>::type> {
  static std::string name() {
    return identifier(omni::meta_for<Value>::qualified_type_name());
  }
  static void define(std::string *text, std::set<std::string> *seen) {
    const auto type = name();
    if (!seen->insert(type).second)
      return;
    const auto names = omni::meta_for<Value>::enumerators();
    std::set<std::int64_t> values;
    for (const auto &entry : names)
      values.insert(static_cast<std::int64_t>(entry.first));
    *text += "enum " + type + " {\n";
    if (values.size() != names.size())
      *text += "  option allow_alias = true;\n";
    // Proto3 needs a zero first value. Preserve real zero names when present.
    if (!values.count(0)) {
      std::string zero = "unspecified";
      while (names.end()
        != std::find_if(names.begin(),
          names.end(),
          [&zero](const typename decltype(names)::value_type &entry) {
            return identifier(entry.second) == zero;
          }))
        zero += '_';
      *text += "  " + type + '_' + zero + " = 0;\n";
    }
    for (const bool zero : {true, false}) {
      for (const auto &entry : names) {
        if (zero == (0 == static_cast<std::int64_t>(entry.first)))
          *text += "  " + type + '_' + identifier(entry.second) + " = "
            + std::to_string(static_cast<std::int64_t>(entry.first)) + ";\n";
      }
    }
    *text += "}\n";
  }
};

template <typename Value>
struct schema<std::vector<Value>> {
  static std::string name() {
    return "repeated " + schema<Value>::name();
  }
  static void define(std::string *text, std::set<std::string> *seen) {
    schema<Value>::define(text, seen);
  }
};

template <typename Key, typename Value>
struct schema<std::map<Key, Value>> {
  static std::string name() {
    return "map<" + schema<Key>::name() + ", " + schema<Value>::name() + ">";
  }
  static void define(std::string *text, std::set<std::string> *seen) {
    schema<Value>::define(text, seen);
  }
};

template <typename Value>
struct schema<compat::optional<Value>> {
  static std::string name() {
    return "optional " + schema<Value>::name();
  }
  static void define(std::string *text, std::set<std::string> *seen) {
    schema<Value>::define(text, seen);
  }
};

struct schema_fields {
  std::string *fields;
  std::string *definitions;
  std::set<std::string> *seen;
  unsigned *index;

  template <typename Field>
  void operator()(Field) const {
    schema<typename Field::type>::define(definitions, seen);
    *fields += "  " + schema<typename Field::type>::name() + " " + Field::name()
      + " = " + std::to_string(++*index) + ";\n";
  }
};

template <typename Value>
struct schema<Value,
  typename std::enable_if<std::is_class<Value>::value
    && !std::is_same<std::string, Value>::value
    && !omni::traits::is<std::vector, Value>()
    && !omni::traits::is<std::map, Value>()
    && !omni::traits::is<compat::optional, Value>()>::type> {
  static std::string name() {
    return identifier(omni::meta_for<Value>::qualified_type_name());
  }
  static void define(std::string *text, std::set<std::string> *seen) {
    const auto type = name();
    if (!seen->insert(type).second)
      return;
    std::string fields;
    unsigned index = 0;
    omni::meta_for<Value>::accessible_data_members()
      | omni::fn::filter<omni::fn::non_static>()
      | omni::fn::each(schema_fields{&fields, text, seen, &index});
    *text += "message " + type + " {\n" + fields + "}\n";
  }
};

template <typename Record>
struct serialize_record {
  const Record *value;

  template <typename _M>
  compat::expected<std::string, std::string> operator()(
    omni::record_meta_t<_M>) const {
    std::string bytes;
    return codec<Record>::write_message(&bytes, *value, 0)
      ? compat::expected<std::string, std::string>{std::move(bytes)}
      : compat::expected<std::string, std::string>{
          compat::unexpected<std::string>{"message nesting exceeds 64 levels"}};
  }
};

template <typename Record>
struct deserialize_record {
  const std::string *bytes;

  template <typename _M>
  compat::expected<Record, std::string> operator()(
    omni::record_meta_t<_M>) const {
    Record value{};
    reader input{bytes->data(), bytes->size(), 0, 0, {}};
    return codec<Record>::read_message(&input, &value)
      ? compat::expected<Record, std::string>{std::move(value)}
      : compat::expected<Record, std::string>{
          compat::unexpected<std::string>{std::move(input.error)}};
  }
};

template <typename Record>
struct render_schema {
  template <typename _M>
  std::string operator()(omni::record_meta_t<_M>) const {
    std::string text = "syntax = \"proto3\";\n\n";
    std::set<std::string> seen;
    schema<Record>::define(&text, &seen);
    return text;
  }
};

} // namespace detail

/**
 * Encode public fields using declaration-order field numbers, starting at one.
 * Proof of concept: scalars, strings, enums, nested records, vectors, maps and
 * optional fields. No Google runtime is required. Reordering fields changes the
 * wire contract. TODO: Validate schema names, reserved numbers and evolution.
 */
template <typename Record>
compat::expected<std::string, std::string> serialize(const Record &value) {
  return omni::reflected_call(detail::serialize_record<Record>{&value},
    omni::type_t<Record>{});
}

/** Decode bounded protobuf messages. Unknown fields are skipped; later singular
 * values win, repetitions append, and omitted fields retain Record{} defaults.
 * Deprecated groups and extensions are outside this proof of concept.
 */
template <typename Record>
compat::expected<Record, std::string> deserialize(const std::string &bytes) {
  return omni::reflected_call(detail::deserialize_record<Record>{&bytes},
    omni::type_t<Record>{});
}

/// Render a proto3 schema matching this mapping's wire numbering.
template <typename Record>
std::string render_proto() {
  return omni::reflected_call(detail::render_schema<Record>{},
    omni::type_t<Record>{});
}

} // namespace protobuf
} // namespace omni

#if defined(OMNI_TOOL_RUN)
// TU-wide: compatibility wrappers expose value_type/error_type dependencies;
// the mapper does not use their own record metadata.
// Ad hoc: int supplies template arguments because requests currently take
// types. Primary-template matching also skips every other specialization.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif
