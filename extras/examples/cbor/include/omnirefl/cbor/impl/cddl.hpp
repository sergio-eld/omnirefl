// SPDX-License-Identifier: MIT
#pragma once

#include <omnirefl/extensions/dictionary.hpp>

namespace omni {
namespace cbor {
namespace reflected_scope {
namespace detail {

inline std::string quoted_key(compat::string_view text) {
  const char hex[] = "0123456789abcdef";
  std::string result{"\""};
  for (const char c : text) {
    const auto byte = static_cast<unsigned char>(c);
    if (byte < 0x20 || byte == 0x7f) {
      result += "\\u00";
      result += hex[byte >> 4];
      result += hex[byte & 15];
    } else {
      if (c == '"' || c == '\\')
        result += '\\';
      result += c;
    }
  }
  return result + '"';
}

struct append_alias {
  std::vector<std::string> &keys;

  template <typename Alias>
  void operator()(Alias) const {
    this->keys.push_back(quoted_key(Alias::view()));
  }
};

// Integral comparisons preserve the input value. After an opaque validator
// the next check may see a transformed value, so stop inferring constraints.
struct integer_checks {
  std::string &type;
  bool &known;

  template <typename Check>
  void operator()(const Check &) const {
    this->known = false;
  }

  template <typename... Check>
  void operator()(const omni::fn::expect::all_t<Check...> &all) const {
    all.checks | omni::fn::each(*this);
  }

  template <typename Bound>
  void operator()(const omni::fn::expect::min_t<Bound> &check) const {
    this->compare(".ge", check.bound);
  }

  template <typename Bound>
  void operator()(const omni::fn::expect::max_t<Bound> &check) const {
    this->compare(".le", check.bound);
  }

  template <typename Bound>
  void operator()(const omni::fn::expect::gt_t<Bound> &check) const {
    this->compare(".gt", check.bound);
  }

  template <typename Bound>
  void operator()(const omni::fn::expect::lt_t<Bound> &check) const {
    this->compare(".lt", check.bound);
  }

  OMNI_CONSTRAINED_TEMPLATE((typename Bound), (std::is_integral<Bound>::value))
  void compare(const char *op, Bound bound) const {
    if (this->known)
      this->type = "(" + this->type + ") " + op + " " + std::to_string(bound);
  }

  // Decimal rendering of a floating bound can change its comparison.
  OMNI_CONSTRAINED_TEMPLATE((typename Bound), (!std::is_integral<Bound>::value))
  void compare(const char *, const Bound &) const {
    this->known = false;
  }
};

struct field_constraints {
  compat::string_view name;
  integer_checks checks;

  template <typename Group>
  void operator()(const Group &group) const {
    if (compat::string_view{std::get<0>(group)} == this->name)
      this->checks(std::get<1>(group));
  }
};

template <typename Selector, bool Input>
struct cddl_schema {
  static constexpr bool input = Input;
  const Selector &select;
  unknown_policy unknown_fields;
  std::string error;

  // Register before descending so recursive records refer back to their rule.
  // Type identity avoids collisions between unrelated records named alike.
  std::vector<std::pair<const void *, std::string>> rules;

  template <typename Policy>
  struct record_fields {
    cddl_schema &context;
    const Policy &policy;
    std::string &body;
    std::string &unknown_key;

    template <typename Meta>
    void operator()(omni::data_member_meta_t<Meta> field) const {
      if (!this->context.error.empty())
        return;
      using value = compat::remove_cv_t<typename decltype(field)::type>;
      std::vector<std::string> keys{quoted_key(
        mapping::resolve_name(this->policy.name_overrides, field.name()))};
      if (Input)
        omni::lookup_dict(this->policy.aliases_by_name, field, std::tuple<>{})
          | omni::fn::each(append_alias{keys});

      const bool omit = !Input && traits::is_optional<value>::value
        && !keep_nulls(this->policy.keep_nulls);
      this->body += Input || omit ? "  ? " : "  ";
      if (keys.size() == 1) {
        this->body += keys.front() + ": ";
      } else {
        // One optional entry with a choice of keys permits at most one
        // spelling. In open maps the wildcard must not absorb a second
        // spelling.
        this->body += "(" + keys.front();
        for (std::size_t i = 1; i < keys.size(); ++i)
          this->body += " / " + keys[i];
        if (this->context.unknown_fields == unknown_policy::allow) {
          for (const auto &key : keys)
            this->unknown_key = "(" + this->unknown_key + " .ne " + key + ")";
        }
        this->body += ") ^ => ";
      }

      // A skipped input member may have no codec (e.g. a built-in array).
      using mapped = compat::conditional_t<Input
          && !omni::fn::is_assignable_t<decltype(field)>::value,
        void,
        value>;
      auto type = field_type(omni::type_t<mapped>{}, omit);
      if (!this->context.error.empty()) {
        this->context.error =
          std::string{field.name()} + ": " + this->context.error;
        return;
      }
      if (std::is_integral<mapped>::value
        && !std::is_same<mapped, bool>::value) {
        const auto bits = width(field, 0);
        if (bits && bits < sizeof(value) * 8 && bits < 64) {
          const bool sign = std::is_signed<value>::value;
          const auto limit = std::uint64_t{1} << (bits - sign);
          type = (sign ? "-" + std::to_string(limit) : "0") + ".."
            + std::to_string(limit - 1);
        }
        if (Input) {
          bool known = true;
          this->policy.validate_fields
            | omni::fn::each(field_constraints{field.name(), {type, known}});
        }
      }
      this->body += type + ",\n";
    }

    // Only bit-fields with a known width expose bit_width().
    template <typename Meta>
    static auto width(omni::data_member_meta_t<Meta> field, int)
      -> decltype(field.bit_width()) {
      return field.bit_width();
    }

    template <typename Meta>
    static unsigned width(omni::data_member_meta_t<Meta>, ...) {
      return 0;
    }

    std::string field_type(omni::type_t<void>, bool) const {
      return "any";
    }

    template <typename T>
    std::string field_type(omni::type_t<T>, bool) const {
      return codec<T>::schema(this->context);
    }

    template <typename T>
    std::string field_type(omni::type_t<compat::optional<T>>, bool omit) const {
      return omit
        ? codec<T>::schema(this->context)
        : codec<compat::optional<T>>::schema(this->context);
    }
  };

  static std::string rule_name(std::size_t index) {
    return index ? "record" + std::to_string(index) : "root";
  }

  template <typename Record>
  std::string record(omni::type_t<Record> type) {
    static_assert(!omni::meta_for<Record>::is_union(),
      "CBOR mapping does not support unions");
    static char id;
    for (std::size_t i = 0; i < this->rules.size(); ++i)
      if (this->rules[i].first == &id)
        return rule_name(i);

    const auto index = this->rules.size();
    this->rules.emplace_back(&id, std::string{});
    const auto policy = compat::invoke(this->select, type);
    const auto fields = omni::meta_for<Record>::accessible_data_members()
      | omni::fn::filter(
        omni::fn::is_non_static && omni::fn::is_non_functional);
    if (!mapping::valid_record_policy(compat::apply(field_names{}, fields),
          policy)) {
      this->error = std::string{"invalid record policy names for "}
        + omni::meta_for<Record>::qualified_type_name();
      return {};
    }

    std::string body = rule_name(index) + " = {\n";
    std::string unknown_key = "tstr";
    fields | omni::fn::filter(policy.filter_fields)
      | omni::fn::each(
        record_fields<decltype(policy)>{*this, policy, body, unknown_key});
    if (this->unknown_fields == unknown_policy::allow)
      body += "  * " + unknown_key + " => any,\n";
    this->rules[index].second = body + "}\n";
    return rule_name(index);
  }

  template <typename Meta>
  auto operator()(omni::record_meta_t<Meta> meta)
    -> compat::expected<std::string, std::string> {
    this->record(omni::type_t<typename decltype(meta)::reflected_type>{});
    if (!this->error.empty())
      return compat::unexpected<std::string>{std::move(this->error)};
    std::string document;
    for (const auto &rule : this->rules)
      document += rule.second;
    return document;
  }
};

} // namespace detail
} // namespace reflected_scope

template <typename Selector>
template <typename Record>
auto serialize_t<Selector>::render_cddl(omni::type_t<Record> type) const
  -> compat::expected<std::string, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::cddl_schema<Selector,
      false>{this->select_policy, unknown_policy::reject, {}, {}},
    type);
}

template <typename Selector>
template <typename Record>
auto deserialize_t<Selector>::render_cddl(omni::type_t<Record> type,
  unknown_policy unknown_fields) const
  -> compat::expected<std::string, std::string> {
  return omni::reflected_call(
    reflected_scope::detail::cddl_schema<Selector,
      true>{this->select_policy, unknown_fields, {}, {}},
    type);
}

} // namespace cbor
} // namespace omni
