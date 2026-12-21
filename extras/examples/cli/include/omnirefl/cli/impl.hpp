#pragma once

#include <omnirefl/extensions/expect.hpp>
#include <omnirefl/extensions/traits.hpp>
#include <omnirefl/functional.hpp>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <tuple>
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
    // Subtract before casting so the magnitude of the signed minimum fits.
    return negative && value
      ? static_cast<Value>(-static_cast<Value>(value - 1) - 1)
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
      || value < -(std::numeric_limits<Value>::max)()
      || (value != 0 && static_cast<Value>(value) == 0))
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

inline std::string option_name(compat::string_view name) {
  std::string result =
    name.empty() ? std::string{} : std::string{name.data(), name.size()};
  std::replace(result.begin(), result.end(), '_', '-');
  return result;
}

struct option {
  compat::string_view cpp_name;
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

inline bool valid_spelling(compat::string_view name) {
  return !name.empty() && '-' != name.front()
    && std::none_of(name.begin(), name.end(), [](char c) {
         return '=' == c || '\0' == c || ' ' == c || '\t' == c || '\r' == c
           || '\n' == c || '\v' == c || '\f' == c;
       });
}

inline auto prepare(std::vector<option> *options)
  -> compat::expected<void, std::string> {
  // Check every name before examining other rows' initial letters.
  for (const auto &entry : *options) {
    if (!valid_spelling(entry.name))
      return compat::unexpected<std::string>{
        "invalid CLI field name: " + entry.name};
    if ("help" == entry.name)
      return compat::unexpected<std::string>{"reserved CLI field name: help"};
    if (std::count_if(options->begin(),
          options->end(),
          [&entry](const option &o) { return entry.name == o.name; })
      != 1)
      return compat::unexpected<std::string>{
        "duplicate CLI field name: " + entry.name};
  }
  for (auto &entry : *options) {
    const char candidate = entry.name.front();
    const auto count = std::count_if(options->begin(),
      options->end(),
      [candidate](const option &o) { return candidate == o.name.front(); });
    // Numeric and dot-prefixed tokens can be negative positionals. Short
    // options are single bytes, so only use ASCII letters.
    if (1 == count && 'h' != candidate
      && (('a' <= candidate && candidate <= 'z')
        || ('A' <= candidate && candidate <= 'Z')))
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

template <typename... Aliases>
auto alias_names(const std::tuple<Aliases...> &)
  -> std::array<compat::string_view, sizeof...(Aliases)> {
  return {{Aliases::view()...}};
}

template <typename... Entries>
auto inspect_aliases(const std::vector<option> &options,
  const std::tuple<Entries...> &aliases)
  -> compat::expected<void, std::string> {
  const auto names = alias_names(compat::apply(
    [](const Entries &...entries) { return std::tuple_cat(entries.second...); },
    aliases));
  for (const auto name : names) {
    const std::string spelling{name.data(), name.size()};
    if (!valid_spelling(name))
      return compat::unexpected<std::string>{
        "invalid CLI alias name: " + spelling};
    if ("help" == name)
      return compat::unexpected<std::string>{"reserved CLI alias name: help"};
    if (std::any_of(options.begin(), options.end(), [name](const option &o) {
          return compat::string_view{o.name} == name;
        }))
      return compat::unexpected<std::string>{
        "CLI alias conflicts with --" + spelling};
  }
  return {};
}

template <typename Aliases>
auto find_long(std::vector<option> *options,
  const Aliases &aliases,
  compat::string_view name) -> std::vector<option>::iterator {
  const auto direct = std::find_if(options->begin(),
    options->end(),
    [name](const option &o) { return compat::string_view{o.name} == name; });
  if (direct != options->end())
    return direct;
  if (!valid_spelling(name))
    return options->end();
  const auto canonical = mapping::resolve_alias(aliases, name);
  if (!canonical)
    return options->end();
  return std::find_if(options->begin(),
    options->end(),
    [canonical](const option &o) {
      return o.cpp_name == compat::string_view{*canonical};
    });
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

template <typename Aliases>
compat::expected<void, std::string> parse(std::vector<option> *options,
  const Aliases &aliases,
  int argc,
  const char *const *argv) {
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
      auto entry = find_long(options, aliases, compat::string_view{name});
      const bool negated =
        options->end() == entry && 0 == name.compare(0, 3, "no-");
      if (negated) {
        name.erase(0, 3);
        entry = find_long(options, aliases, compat::string_view{name});
      }
      if (options->end() == entry || (negated && !entry->flag))
        return compat::unexpected<std::string>{"unknown option: " + token};
      std::string value = negated ? "false" : "true";
      if (std::string::npos != split) {
        if (negated)
          return compat::unexpected<std::string>{
            "negated flag takes no value: " + token};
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

} // namespace detail

namespace reflected_scope {
namespace detail {

// Enum conversion needs metadata; fundamental conversion remains independent.
template <typename Value, typename = void>
struct scalar: omni::cli::detail::scalar<Value> {};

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
    return scalar<Value>::read(text).transform([](Value value) {
      return compat::make_optional(std::move(value));
    });
  }
};

// Only bitfields can truncate a value of the declared type. Other fields may
// have no comparison or numeric conversion, so keep those expressions separate.
OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Meta),
  (!data_member_meta_t<Meta>::is_bitfield()))
auto store_field(data_member_binding_t<Record, Meta> field,
  typename data_member_meta_t<Meta>::type &&value)
  -> compat::expected<void, std::string> {
  field.set_value(std::move(value));
  return {};
}

OMNI_CONSTRAINED_TEMPLATE((typename Record, typename Meta),
  (data_member_meta_t<Meta>::is_bitfield()))
auto store_field(data_member_binding_t<Record, Meta> field,
  typename data_member_meta_t<Meta>::type &&value)
  -> compat::expected<void, std::string> {
  field.set_value(value);
  if (field.value() != value) {
    using T = typename data_member_meta_t<Meta>::type;
    const auto number = value < static_cast<T>(0)
      ? std::to_string(static_cast<long long>(value))
      : std::to_string(static_cast<unsigned long long>(value));
    return compat::unexpected<std::string>{"cannot represent " + number + " in "
      + std::to_string(field.bit_width()) + " bits"};
  }
  return {};
}

OMNI_CONSTRAINED_TEMPLATE((typename Field),
  (traits::is<data_member_binding_t, Field>()))
typename std::enable_if<!omni::traits::is<std::vector, typename Field::type>()
    && !omni::traits::is<std::map, typename Field::type>(),
  compat::expected<void, std::string>>::type
  assign(Field field, const std::string &text) {
  return scalar<typename Field::type>::read(text).and_then(
    [field](typename Field::type value) {
      return store_field(field, std::move(value));
    });
}

OMNI_CONSTRAINED_TEMPLATE((typename Field),
  (traits::is<data_member_binding_t, Field>()))
typename std::enable_if<omni::traits::is<std::vector, typename Field::type>(),
  compat::expected<void, std::string>>::type
  assign(Field field, const std::string &text) {
  return scalar<typename Field::type::value_type>::read(text).transform(
    [field](typename Field::type::value_type value) {
      field.ref().push_back(std::move(value));
    });
}

OMNI_CONSTRAINED_TEMPLATE((typename Field),
  (traits::is<data_member_binding_t, Field>()))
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

inline std::string primary_name(compat::monostate, compat::string_view name) {
  return omni::cli::detail::option_name(name);
}

template <typename Token>
std::string primary_name(Token, compat::string_view) {
  return std::string{Token::view().data(), Token::view().size()};
}

// C++11 named visitor: each logical field creates exactly one option row.
template <typename Policy>
struct collect_options {
  const Policy &policy;
  std::vector<omni::cli::detail::option> *options;

  template <typename Record, typename Meta>
  void operator()(data_member_binding_t<Record, Meta> field) const {
    using Field = decltype(field);
    static_assert(!Field::is_const(), "CLI fields must be writable");
    using value = typename Field::type;
    constexpr bool flag = std::is_same<bool, value>::value;
    constexpr bool sequence =
      traits::is_specialization_of<std::vector, value>();
    constexpr bool mapping = traits::is_specialization_of<std::map, value>();
    // A null destination checks for a configured default without producing it
    // for help.
    mapping::reflected_scope::detail::record_field_default<typename Field::meta>
      configured{nullptr, false};
    this->policy.defaults_by_name | omni::fn::each(std::ref(configured));
    const bool required = !configured.found && !flag && !sequence && !mapping
      && !std::is_enum<value>::value
      && !traits::is_specialization_of<compat::optional, value>()
      && !field.has_default_value_access();
    const auto replacement = omni::lookup_dict(this->policy.name_overrides,
      field,
      compat::monostate{});
    this->options->push_back({compat::string_view{field.name()},
      primary_name(replacement, field.name()),
      field.documentation(),
      flag,
      sequence || mapping,
      sequence || required,
      required,
      false,
      '\0',
      [field](const std::string &text) { return assign(field, text); }});
  }
};

// Returned assignment callbacks borrow *record until parsing/help completes.
template <typename Record, typename Policy>
auto prepare_options(const Policy &policy, Record *record)
  -> compat::expected<std::vector<omni::cli::detail::option>, std::string> {
  static_assert(!omni::meta_for<Record>::is_union(),
    "CLI mapping does not support unions");
  if (!mapping::valid_record_policy(omni::type_t<Record>{}, policy))
    return compat::unexpected<std::string>{"invalid CLI record policy for "
      + std::string{omni::meta_for<Record>::type_name()}};
  std::vector<omni::cli::detail::option> options;
  const auto binding = omni::meta_for<Record>::bind(*record);
  binding.accessible_data_members()
    | omni::fn::filter(omni::fn::is_non_static && omni::fn::is_non_functional)
    | omni::fn::filter(policy.filter_fields)
    | omni::fn::each(collect_options<Policy>{policy, &options});
  const auto prepared = omni::cli::detail::prepare(&options);
  if (!prepared)
    return compat::unexpected<std::string>{prepared.error()};
  const auto aliases =
    omni::cli::detail::inspect_aliases(options, policy.aliases_by_name);
  if (!aliases)
    return compat::unexpected<std::string>{aliases.error()};
  return options;
}

// Shared expectations report the failed comparison without the bound.
inline std::string validation_error(fn::expect::error reason) {
  switch (reason) {
  case fn::expect::error::min:
    return "value is below the minimum";
  case fn::expect::error::max:
    return "value is above the maximum";
  case fn::expect::error::gt:
    return "value must exceed the lower bound";
  case fn::expect::error::lt:
    return "value must be below the upper bound";
  case fn::expect::error::negated:
    return "value matches an excluded condition";
  }
  return "unknown validation error";
}

template <typename Error>
std::string validation_error(const Error &value) {
  const compat::string_view error{value};
  return error.empty()
    ? std::string{}
    : std::string{error.data(), error.size()};
}

// Runtime keys can pair a validator with unrelated fields during compilation.
using mapping::reflected_scope::detail::policy_validator_for;

OMNI_CONSTRAINED_TEMPLATE((typename Check, typename Value),
  (!policy_validator_for<const Check &, Value>::value))
auto validate(const Check &, Value &&) -> compat::expected<Value, std::string> {
  return compat::unexpected<std::string>{
    "validator does not accept the configured value type"};
}

OMNI_CONSTRAINED_TEMPLATE((typename Check, typename Value),
  (policy_validator_for<const Check &, Value>::value))
auto validate(const Check &check, Value &&value)
  -> compat::expected<Value, std::string> {
  auto checked = compat::invoke(check, std::move(value));
  static_assert(traits::is_expected_like<decltype(checked)>::value,
    "CLI validators return expected<T, Error>");
  // Expected-like user results need not provide transform_error.
  if (!checked)
    return compat::unexpected<std::string>{validation_error(checked.error())};
  return std::move(*checked);
}

template <typename Meta, typename Value>
struct validate_group {
  Value *value;

  // Delay instantiation: a generic validator may only compile for its named
  // field.
  template <typename Group>
  auto selected(const Group &, std::false_type) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::monostate{};
  }

  template <typename Group>
  auto selected(const Group &group, std::true_type) const
    -> compat::expected<compat::monostate, std::string> {
    return validate(std::get<1>(group), std::move(*this->value))
      .transform([this](Value validated) {
        *this->value = std::move(validated);
        return compat::monostate{};
      });
  }

  template <typename Group>
  auto select(const Group &group, std::true_type) const
    -> compat::expected<compat::monostate, std::string> {
    using key_type = typename std::tuple_element<0, Group>::type;
    return this->selected(group,
      compat::bool_constant<key_type::equals(
        data_member_meta_t<Meta>::name())>{});
  }

  template <typename Group>
  auto select(const Group &group, std::false_type) const
    -> compat::expected<compat::monostate, std::string> {
    return compat::string_view{std::get<0>(group)}
        == compat::string_view{data_member_meta_t<Meta>::name()}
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

template <typename Policy>
struct validate_field {
  const Policy &policy;
  using iterator = std::vector<omni::cli::detail::option>::const_iterator;

  template <typename Record, typename Meta>
  auto operator()(iterator entry,
    data_member_binding_t<Record, Meta> field) const
    -> compat::expected<iterator, std::string> {
    using Field = decltype(field);
    // Both traversals use the same filtered bindings in declaration order.
    const auto &option = *entry++;
    compat::optional<typename Field::type> replacement;
    if (!option.seen) {
      mapping::reflected_scope::detail::record_field_default<
        typename Field::meta>
        configured{&replacement, false};
      this->policy.defaults_by_name | omni::fn::each(std::ref(configured));
    }
    if (!replacement
      && !std::tuple_size<decltype(this->policy.validate_fields)>::value)
      return entry;
    typename Field::type value =
      replacement ? std::move(*replacement) : std::move(field).value();
    const auto checked = omni::fn::try_fold(
      validate_group<Meta, typename Field::type>{std::addressof(value)},
      compat::expected<compat::monostate, std::string>{compat::monostate{}},
      this->policy.validate_fields);
    if (!checked)
      return compat::unexpected<std::string>{
        "--" + option.name + ": " + checked.error()};
    const auto stored = store_field(field, std::move(value));
    if (!stored)
      return compat::unexpected<std::string>{
        "--" + option.name + ": " + stored.error()};
    return entry;
  }
};

template <typename Value>
struct record_validation {
  template <typename Policy>
  static auto apply(const Policy &policy,
    Value *value,
    const std::vector<omni::cli::detail::option> &options)
    -> compat::expected<Value, std::string> {
    const auto binding = omni::meta_for<Value>::bind(*value);
    const auto checked = omni::fn::try_fold(validate_field<Policy>{policy},
      compat::expected<typename validate_field<Policy>::iterator, std::string>{
        options.begin()},
      binding.accessible_data_members()
        | omni::fn::filter(
          omni::fn::is_non_static && omni::fn::is_non_functional)
        | omni::fn::filter(policy.filter_fields));
    return checked.and_then(
      [&policy, value](typename validate_field<Policy>::iterator) {
        return finish(policy.finalize, value);
      });
  }

  static auto finish(const omni::fn::identity &, Value *value)
    -> compat::expected<Value, std::string> {
    return std::move(*value);
  }

  template <typename Finalize>
  static auto finish(const Finalize &finalize, Value *value)
    -> compat::expected<Value, std::string> {
    return validate(finalize, std::move(*value));
  }
};

template <typename Record, typename Policy>
struct deserialize_record {
  const Policy &policy;
  int argc;
  const char *const *argv;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<Record, std::string> {
    Record record{};
    auto options = prepare_options(this->policy, &record);
    if (!options)
      return compat::unexpected<std::string>{options.error()};
    const auto parsed = omni::cli::detail::parse(&*options,
      this->policy.aliases_by_name,
      this->argc,
      this->argv);
    if (!parsed)
      return compat::unexpected<std::string>{parsed.error()};
    return record_validation<Record>::apply(this->policy, &record, *options);
  }
};

template <typename Record, typename Policy>
struct render_help_record {
  const Policy &policy;

  template <typename _M>
  auto operator()(omni::record_meta_t<_M>) const
    -> compat::expected<std::string, std::string> {
    Record record{};
    return prepare_options(this->policy, &record)
      .transform(omni::cli::detail::help);
  }
};

} // namespace detail
} // namespace reflected_scope

template <typename Policy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value
    && std::is_default_constructible<Record>::value))
auto deserialize_t<Policy>::
  operator()(omni::type_t<Record> record_type,
    int argc,
    const char *const *argv) const -> compat::expected<Record, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::deserialize_record<Record, Policy>{this->policy,
      argc,
      argv},
    record_type);
}

template <typename Policy>
OMNI_CONSTRAINED_TEMPLATE_REDECL((typename Record),
  (std::is_class<Record>::value && !std::is_const<Record>::value
    && std::is_default_constructible<Record>::value))
auto render_help_t<Policy>::
  operator()(omni::type_t<Record> record_type) const
  -> compat::expected<std::string, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::render_help_record<Record, Policy>{this->policy},
    record_type);
}

} // namespace cli
} // namespace omni
