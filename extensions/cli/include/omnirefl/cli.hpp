// SPDX-License-Identifier: MIT
// Copyright (c) 2024 Sergei Kolesnik

#pragma once

#include <omnirefl/extensions/compat.hpp>
#include <omnirefl/functional.hpp>
#include <omnirefl/reflected_scope.hpp>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace omni {
namespace cli {
namespace detail {

template <typename>
struct unsupported: std::false_type {};

template <typename Value, typename = void>
struct scalar {
  static compat::expected<Value, std::string> read(const std::string &) {
    static_assert(unsupported<Value>::value, "Unsupported CLI field type");
    return compat::unexpected<std::string>{"unsupported CLI field type"};
  }
};

template <typename Value>
struct scalar<Value,
  typename std::enable_if<std::is_integral<Value>::value
    && !std::is_same<bool, Value>::value>::type> {
  static compat::expected<Value, std::string> read(const std::string &text) {
    if (text.empty())
      return compat::unexpected<std::string>{"expected an integer"};
    if (std::string::npos != text.find_first_not_of("+-0123456789")
      || (1 < text.size() && std::string::npos != text.find_first_of("+-", 1)))
      return compat::unexpected<std::string>{
        "invalid or out-of-range integer: " + text};
    // strto* uses errno for overflow; do not leak that change to the caller.
    const int saved = errno;
    errno = 0;
    char *end = nullptr;
    const bool negative = '-' == text.front();
    const auto value =
      std::strtoull(text.c_str() + (negative ? 1 : 0), &end, 10);
    const bool overflow = ERANGE == errno;
    errno = saved;
    const auto positive_limit =
      static_cast<unsigned long long>((std::numeric_limits<Value>::max)());
    const auto limit = negative && std::is_signed<Value>::value
      ? positive_limit + 1
      : positive_limit;
    if (overflow || end != text.data() + text.size()
      || end == text.data() + (negative ? 1 : 0) || value > limit
      || (negative && !std::is_signed<Value>::value))
      return compat::unexpected<std::string>{
        "invalid or out-of-range integer: " + text};
    return negative
      ? static_cast<Value>(
          -static_cast<Value>(value - (value ? 1 : 0)) - (value ? 1 : 0))
      : static_cast<Value>(value);
  }
};

template <typename Value>
struct scalar<Value,
  typename std::enable_if<std::is_floating_point<Value>::value>::type> {
  static compat::expected<Value, std::string> read(const std::string &text) {
    const int saved = errno;
    errno = 0;
    char *end = nullptr;
    const auto value = std::strtold(text.c_str(), &end);
    const bool overflow = ERANGE == errno;
    errno = saved;
    if (text.empty() || end != text.data() + text.size() || overflow
      || !std::isfinite(value) || value > (std::numeric_limits<Value>::max)()
      || value < -(std::numeric_limits<Value>::max)())
      return compat::unexpected<std::string>{
        "invalid or out-of-range number: " + text};
    return static_cast<Value>(value);
  }
};

template <>
struct scalar<bool> {
  static compat::expected<bool, std::string> read(const std::string &text) {
    if ("true" == text || "1" == text)
      return true;
    if ("false" == text || "0" == text)
      return false;
    return compat::unexpected<std::string>{"expected true or false: " + text};
  }
};

template <>
struct scalar<std::string> {
  static compat::expected<std::string, std::string> read(std::string text) {
    return text;
  }
};

template <typename Value>
struct scalar<Value,
  typename std::enable_if<std::is_enum<Value>::value>::type> {
  static compat::expected<Value, std::string> read(const std::string &text) {
    const auto names = omni::meta_for<Value>::enumerators();
    const auto found = std::find_if(names.begin(),
      names.end(),
      [&text](const typename decltype(names)::value_type &entry) {
        return text == entry.second;
      });
    if (names.end() == found)
      return compat::unexpected<std::string>{"unknown enum value: " + text};
    return found->first;
  }
};

template <typename Value>
struct scalar<compat::optional<Value>> {
  static compat::expected<compat::optional<Value>, std::string> read(
    const std::string &text) {
    return scalar<Value>::read(text).transform(
      [](Value value) { return compat::make_optional(std::move(value)); });
  }
};

struct option {
  std::string name;
  std::string documentation;
  bool flag;
  bool repeated;
  bool positional;
  bool required;
  bool seen;
  char short_name;
  std::function<compat::expected<void, std::string>(const std::string &)>
    assign;
};

template <typename Field>
typename std::enable_if<!omni::traits::is<std::vector, typename Field::type>()
    && !omni::traits::is<std::map, typename Field::type>(),
  compat::expected<void, std::string>>::type
  assign(Field field, const std::string &text) {
  return scalar<typename Field::type>::read(text).and_then(
    [field](typename Field::type value) mutable
      -> compat::expected<void, std::string> {
      if (Field::has_reference_access()) {
        field.set_value(std::move(value));
      } else {
        // Packed scalars and bitfields need a round-trip truncation check.
        field.set_value(value);
        if (field.value() != value)
          return compat::unexpected<std::string>{
            "value does not fit the field"};
      }
      return {};
    });
}

template <typename Field>
typename std::enable_if<omni::traits::is<std::vector, typename Field::type>(),
  compat::expected<void, std::string>>::type
  assign(Field field, const std::string &text) {
  return scalar<typename Field::type::value_type>::read(text).transform(
    [field](typename Field::type::value_type value) {
      field.ref().push_back(std::move(value));
    });
}

template <typename Field>
typename std::enable_if<omni::traits::is<std::map, typename Field::type>(),
  compat::expected<void, std::string>>::type
  assign(Field field, const std::string &text) {
  const auto split = text.find('=');
  if (std::string::npos == split)
    return compat::unexpected<std::string>{"expected KEY=VALUE: " + text};
  auto key =
    scalar<typename Field::type::key_type>::read(text.substr(0, split));
  if (!key)
    return compat::unexpected<std::string>{key.error()};
  auto value =
    scalar<typename Field::type::mapped_type>::read(text.substr(split + 1));
  if (!value)
    return compat::unexpected<std::string>{value.error()};
  field.ref()[std::move(*key)] = std::move(*value);
  return {};
}

// C++11 compat for a generic capturing lambda populating the runtime table.
struct collect_options {
  std::vector<option> *options;

  template <typename Field>
  void operator()(Field field) const {
    static_assert(!Field::is_const(), "CLI fields must be writable");
    using value = typename Field::type;
    std::string name = field.name();
    std::replace(name.begin(), name.end(), '_', '-');
    constexpr bool flag = std::is_same<bool, value>::value;
    constexpr bool sequence = omni::traits::is<std::vector, value>();
    constexpr bool mapping = omni::traits::is<std::map, value>();
    options->push_back({name,
      field.documentation(),
      flag,
      sequence || mapping,
      sequence
        || (!flag && !mapping && !std::is_enum<value>::value
          && !omni::traits::is<compat::optional, value>()
          && !Field::has_default_value_access()),
      !flag && !sequence && !mapping && !std::is_enum<value>::value
        && !omni::traits::is<compat::optional, value>()
        && !Field::has_default_value_access(),
      false,
      '\0',
      [field](const std::string &text) { return assign(field, text); }});
  }
};

inline compat::expected<void, std::string> prepare(
  std::vector<option> *options) {
  for (auto &entry : *options) {
    if (entry.name.empty() || '-' == entry.name.front())
      return compat::unexpected<std::string>{
        "invalid CLI field name: " + entry.name};
    if ("help" == entry.name)
      return compat::unexpected<std::string>{"reserved CLI field name: help"};
    const char candidate = entry.name.front();
    const auto count = std::count_if(options->begin(),
      options->end(),
      [candidate](const option &o) { return candidate == o.name.front(); });
    if (1 == count && 'h' != candidate)
      entry.short_name = candidate;
    // Only a trailing vector consumes a variadic positional tail.
    if (entry.positional && entry.repeated
      && options->data() + options->size()
        != std::find_if(&entry + 1,
          options->data() + options->size(),
          [](const option &o) { return o.positional; }))
      entry.positional = false;
  }
  return {};
}

inline std::string help(const std::vector<option> &options) {
  std::string text = "Options:\n  -h, --help\n      Show this help.\n";
  for (const auto &entry : options) {
    text += "  ";
    if (entry.short_name)
      text += std::string{"-"} + entry.short_name + ", ";
    text += "--" + entry.name + (entry.flag ? "" : " VALUE");
    if (entry.repeated)
      text += " (repeatable)";
    if (entry.required)
      text += " (required; also positional)";
    text += "\n      " + entry.documentation + '\n';
  }
  return text;
}

inline compat::expected<void, std::string>
  parse(std::vector<option> *options, int argc, const char *const *argv) {
  if (argc < 0 || (argc && !argv))
    return compat::unexpected<std::string>{"invalid argc/argv"};
  bool named = true;
  for (int index = 1; index < argc; ++index) {
    if (!argv[index])
      return compat::unexpected<std::string>{"null argument"};
    const std::string token = argv[index];
    if (named && "--" == token) {
      named = false;
      continue;
    }
    if (named && ("--help" == token || "-h" == token))
      return compat::unexpected<std::string>{help(*options)};
    if (named && token.size() > 2 && 0 == token.compare(0, 2, "--")) {
      const auto split = token.find('=');
      std::string name = token.substr(2, split - 2);
      auto entry = std::find_if(options->begin(),
        options->end(),
        [&name](const option &o) { return name == o.name; });
      const bool negated =
        options->end() == entry && 0 == name.compare(0, 3, "no-");
      if (negated) {
        name.erase(0, 3);
        entry = std::find_if(options->begin(),
          options->end(),
          [&name](const option &o) { return name == o.name; });
      }
      if (options->end() == entry || (negated && !entry->flag))
        return compat::unexpected<std::string>{"unknown option: " + token};
      std::string value = negated ? "false" : "true";
      if (std::string::npos != split) {
        if (negated)
          return compat::unexpected<std::string>{"negated flag takes no value"};
        value = token.substr(split + 1);
      } else if (!entry->flag) {
        if (++index >= argc || !argv[index])
          return compat::unexpected<std::string>{"missing value for --" + name};
        value = argv[index];
      }
      const auto result = entry->assign(value);
      if (!result)
        return compat::unexpected<std::string>{
          "--" + name + ": " + result.error()};
      entry->seen = true;
    } else if (named && token.size() > 1 && '-' == token.front()
      && (token[1] < '0' || token[1] > '9') && '.' != token[1]) {
      for (std::size_t offset = 1; offset < token.size(); ++offset) {
        const char alias = token[offset];
        if ('h' == alias)
          return compat::unexpected<std::string>{help(*options)};
        const auto entry = std::find_if(options->begin(),
          options->end(),
          [alias](const option &o) { return alias == o.short_name; });
        if (options->end() == entry)
          return compat::unexpected<std::string>{
            "unknown short option: -" + std::string(1, alias)};
        std::string value = "true";
        if (!entry->flag) {
          value = token.substr(offset + 1);
          if (value.empty()) {
            if (++index >= argc || !argv[index])
              return compat::unexpected<std::string>{
                "missing value for --" + entry->name};
            value = argv[index];
          }
          offset = token.size();
        }
        const auto result = entry->assign(value);
        if (!result)
          return compat::unexpected<std::string>{
            "--" + entry->name + ": " + result.error()};
        entry->seen = true;
      }
    } else {
      const auto entry =
        std::find_if(options->begin(), options->end(), [](const option &o) {
          return o.positional && (!o.seen || o.repeated);
        });
      if (options->end() == entry)
        return compat::unexpected<std::string>{
          "unexpected positional: " + token};
      const auto result = entry->assign(token);
      if (!result)
        return compat::unexpected<std::string>{
          entry->name + ": " + result.error()};
      entry->seen = true;
    }
  }
  const auto missing = std::find_if(options->begin(),
    options->end(),
    [](const option &o) { return o.required && !o.seen; });
  if (options->end() != missing)
    return compat::unexpected<std::string>{
      "missing required argument: --" + missing->name};
  return {};
}

template <typename Record>
struct record_parser {
  int argc;
  const char *const *argv;

  template <typename _M>
  compat::expected<Record, std::string> operator()(
    omni::record_meta_t<_M> meta) const {
    static_assert(!meta.is_union(), "CLI mapping does not support unions");
    Record record{};
    std::vector<option> options;
    const auto binding = meta.bind(record);
    binding.accessible_data_members()
      | omni::fn::filter<omni::fn::non_static>()
      | omni::fn::each(collect_options{&options});
    const auto prepared = prepare(&options);
    if (!prepared)
      return compat::unexpected<std::string>{prepared.error()};
    const auto result = parse(&options, argc, argv);
    return result ? compat::expected<Record, std::string>{std::move(record)}
                  : compat::expected<Record, std::string>{
                      compat::unexpected<std::string>{result.error()}};
  }
};

template <typename Record>
struct help_renderer {
  template <typename _M>
  std::string operator()(omni::record_meta_t<_M> meta) const {
    Record record{};
    std::vector<option> options;
    const auto binding = meta.bind(record);
    binding.accessible_data_members()
      | omni::fn::filter<omni::fn::non_static>()
      | omni::fn::each(collect_options{&options});
    const auto prepared = prepare(&options);
    return prepared ? help(options) : prepared.error();
  }
};

} // namespace detail

/**
 * Map Unix-style arguments into a default-constructible record without
 * exceptions. Fields supply --names (underscores become hyphens), documentation
 * and types. Unique first letters also work as short options; -h/--help are
 * reserved. Required scalars also accept declaration-order positional values; a
 * trailing vector collects the positional tail. Vectors append and maps accept
 * repeated KEY=VALUE. Enums retain their initialized value when omitted.
 * Boolean flags accept --flag, --no-flag or --flag=false. Later scalar/map
 * values replace earlier ones. Missing fields with reflected defaults remain
 * initialized.
 *
 * Proof of concept: flat records, arithmetic/string/enum/optional fields,
 * vectors of scalars and maps of scalars. Nested records and custom converters
 * are TBD. For a successful help exit, handle -h/--help with render_help before
 * parsing.
 */
template <typename Record>
compat::expected<Record, std::string> parse_cli(int argc,
  const char *const *argv) {
  static_assert(std::is_default_constructible<Record>::value,
    "CLI records must be default constructible");
  return omni::reflected_call(detail::record_parser<Record>{argc, argv},
    omni::type_t<Record>{});
}

/// Generate help from field names and declaration comments, without parsing.
template <typename Record>
std::string render_help() {
  return omni::reflected_call(detail::help_renderer<Record>{},
    omni::type_t<Record>{});
}

} // namespace cli
} // namespace omni

#if defined(OMNI_TOOL_RUN)
// TU-wide: compatibility wrappers expose value_type/error_type dependencies;
// the mapper does not use their own record metadata.
// Ad hoc: int supplies template arguments because requests currently take
// types. Primary-template matching also skips every other specialization.
OMNI_SKIP_METADATA(omni::compat::optional<int>,
  omni::compat::expected<int, int>);
#endif
