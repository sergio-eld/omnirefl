/** Executable JSON/YAML mapping guide.
 * Examples use C++20 syntax for simplicity. Equivalent implementations are
 * possible through Omnirefl's C++11-compatible interfaces.
 *
 * Search for TEST(suite, topic) or TEST_P(suite, topic) for an entry point.
 * The contents follow source order; topics may have dedicated model namespaces.
 *
 * Basics
 *   basics.deserialize_record - default mapping and nested type discovery
 *   basics.deserialize_record_invalid_input
 *     values, diagnostics, and warnings
 *   basics.malformed_input - invalid document syntax
 *   basics.inferred_validation - C++ types determine required and valid fields
 *   basics.serialize_record - choose JSON or YAML output
 *   basics.scalar_and_sequence_roots - documents need not be objects
 *   basics.enum_mapping - declared names and unknown-name rejection
 *   basics.variant_values - untagged alternatives selected by representation
 *   basics.sequences - vectors of records and nested vectors
 *   basics.optional_fields - missing, null, present, and invalid values
 *   basics.serialize_optional_fields - empty optionals become null
 *   basics.optional_sequence_elements - omit empty optional elements
 *   basics.key_value_ranges - map string-keyed objects
 *   basics.custom_scalar_mapping
 *     map a wrapper through the default scalar mappers
 *   basics.custom_record_mapping
 *     reuse record mapping and member customizations
 *   basics.in_place_mapping_customization
 *     customize the mapping lookup used by deserialize and serialize
 *
 * Advanced
 *   advanced.local_configuration - customize config with fru_config
 *   advanced.explicit_configuration - construct a configured deserializer
 *   advanced.keep_nulls - shared omission policy and local null overrides
 *   advanced.unknown_fields - reject, ignore, or warn about unknown fields
 *   advanced.duplicate_fields - choose a repeated field occurrence
 *   advanced.error_limit - experimental collection of multiple errors
 *   advanced.warning_limit - fail when the warning limit is exceeded
 *   advanced.map_by_schema - map an existing tree and retain structured issues
 *   advanced.fundamental_mapping_results
 *     decoded values and conversion errors
 *   advanced.deserialize_into - map a non-default-constructible record
 *
 * Advanced: diagnostics
 *   diagnostics.structured_issues - issue codes, values, and paths
 *   diagnostics.rendering - render retained issues on demand
 *   diagnostics.custom_results - choose and compose the diagnostics result
 *   diagnostics.valid_values_with_warnings - success can retain warnings
 *
 * Advanced: customization and composition
 *   advanced.custom_scalar_mapping_cpp11
 *     C++11 class registration and mapper composition
 *   advanced.custom_container_mapping
 *     reuse range mapping for a container wrapper
 *   advanced.custom_string_mapping - reuse string mapping for a string wrapper
 *   advanced.composed_integer_mapping - wrap a node-only expected conversion
 *   advanced.composed_boolean_mapping - construct an application flag
 *   advanced.composed_real_mapping - pass state to a value conversion
 *   advanced.composed_string_mapping - select a template result by type tag
 *   advanced.composed_arithmetic_mapping - numeric templates and diagnostics
 *   advanced.composed_arithmetic_shape_errors
 *     incompatible numeric categories
 *   advanced.composed_enum_mapping - choose custom protocol names
 *   advanced.composed_range_mapping - construct a wrapper around a sequence
 *   advanced.composed_optional_mapping - construct nullable wrappers
 *   advanced.composed_record_mapping - nested lookup for vector elements
 *   advanced.mutating_scalar_mapping - exceptional pointer-only conversion
 *   advanced.mutating_record_mapping - existing records and state delegation
 *   advanced.record_policy - share field selection between reader and writer
 *   advanced.missing_field_defaults - values for omitted input fields
 *   advanced.member_initializer_defaults - declared C++ member initializers
 *   advanced.policy_names - override record field and enum names
 *   advanced.policy_aliases - additional input names
 *   advanced.field_validation - named checks and composed field validation
 *   advanced.record_validation - validate whole records, including nested ones
 *   advanced.path_specific_mapping - customize one use of a nested type
 *   advanced.tree_ownership - choose owning or borrowed string storage
 *   advanced.borrowed_input - tree and diagnostic lifetimes
 *
 * Examples
 *   customization_mapping.default_and_custom_adapters_round_trip
 *     select scalar, container, record, and custom mappings
 *   customization_mapping.standard_range_insertion
 *     reuse insertion adapters without another mapping adapter
 *   customization_mapping.field_aliases - accept alternate record field names
 *   customization_mapping.enum_aliases - accept alternate enumerator names
 *   extended_container_mapping.appends_members_and_restores_them
 *     combine an inherited container with appended record members
 *   extended_container_mapping.customizes_appended_members_by_schema_path
 *     select a named C++ field represented as an array element
 *   invalid_extended_container_mapping.rejects_invalid_contents
 *     reject missing or invalid values before modifying the destination
 *   customization_mapping_limits.collects_default_and_custom_conversion_errors
 *     report conversion failures and apply core error limits
 *   customization_optional_mapping.maps_nullable_values - null and conversion
 *   customization_mapping.user_optional_operations_reuse_mapping_adapters
 *     opt in a custom wrapper through its standard-like interface
 *   customization_mapping.omits_empty_optional_sequence_elements
 *     skip empty wrappers without dropping present zero values
 *   customization_mapping.optional_record_uses_discovered_value_type
 *     reach record metadata through an optional wrapper
 *   customization_mapping.emits_enumerator_names - serialize enum names
 *   customization_enum_mapping.accepts_only_declared_string_names
 *     validate enum input kind and name membership
 */

#include <gtest/gtest.h>

#include <omnirefl/functional.hpp>

// Mapping callables, parsing, config, diagnostics, and shared value checks.
#include <omnirefl/serialization/ryml.hpp>
#include <omnirefl/extensions/expect.hpp>

#include <algorithm>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#if defined(__GNUC__) && !defined(__clang__)
// GCC warns about GTest's internal conditionals in unbraced assertion guards.
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wdangling-else"
#endif

namespace {

// Defined at the end to keep document-comparison glue out of the examples.
testing::AssertionResult same_document(std::string expected,
  std::string actual);

namespace basic_mapping {

struct endpoint {
  std::string host;
  unsigned port;
};

struct service {
  std::string name;
  endpoint upstream;
  std::vector<std::string> tags;
};

enum class status { ready, busy };

} // namespace basic_mapping

/** `deserialize` accepts JSON or YAML and maps it to the requested C++ type.
 * Instrumentation discovers nested types through the reflection dependency
 * protocol: `service::upstream` exposes `endpoint` as a dependency.
 * With CMake, `omni_reflected_target` supplies the generated metadata header.
 * See `advanced.local_configuration` for local configuration. */
TEST(basics, deserialize_record) {
  using namespace std::string_literals;

  // `omni::type<T>` supplies a type tag; C++11: `omni::type_t<T>{}`.
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_mapping::service>,
    R"(
{
  "name": "gateway",
  "upstream": {
    "host": "api.example.com",
    "port": 443
  },
  "tags": ["public", "https"]
}
)");

  EXPECT_TRUE(result.value.has_value());
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ("gateway", result.value->name);
    EXPECT_EQ("api.example.com", result.value->upstream.host);
    EXPECT_EQ(443U, result.value->upstream.port);
    const std::vector expected_tags{"public"s, "https"s};
    EXPECT_EQ(expected_tags, result.value->tags);
  }
}

/** `deserialize` returns `with_diagnostics_t<T, D>`, containing the mapped
 * object in `.value` (`optional<T>`) and a report in `.diagnostics` (`D`).
 * The default report is rendered text. Failure leaves `.value` empty, as with
 * the invalid `port` below. Success provides a value but may still carry
 * warnings; see `diagnostics.valid_values_with_warnings`.
 *
 * Reported locations use JSON Pointer paths (RFC 6901), such as
 * `/upstream/port`.
 * For structured reports from an existing tree, see
 * `advanced.map_by_schema`. */
TEST(basics, deserialize_record_invalid_input) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_mapping::service>,
    R"(
{
  "name": "gateway",
  "upstream": {"host": "api.example.com", "port": "https"},
  "tags": ["public", "https"]
}
)");

  EXPECT_FALSE(result.value.has_value());
  EXPECT_EQ("/upstream/port: expected integer, found scalar",
    result.diagnostics);
}

/** Malformed documents fail during parsing, before C++ field validation.
 * They use the same result interface as mapping errors. */
TEST(basics, malformed_input) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_mapping::service>, R"({"name":)");

  EXPECT_FALSE(result.value);
  EXPECT_FALSE(result.diagnostics.empty());
}

namespace policy_examples {

struct measurement { int value; };

} // namespace policy_examples

/** Validation is inferred from destination C++ types: a plain `int` field is
 * required and accepts neither a string nor null. Optional fields are shown
 * below. */
TEST(basics, inferred_validation) {
  using namespace std::literals;

  const std::vector cases{
    std::pair{"{}"s, "/value: missing field"sv},
    std::pair{R"({"value": "bad"})"s,
      "/value: expected integer, found scalar"sv},
    std::pair{R"({"value": null})"s,
      "/value: expected integer, found null"sv},
  };

  for (const auto &[document, diagnostic] : cases) {
    SCOPED_TRACE(document);
    const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
      omni::type<policy_examples::measurement>, document);

    EXPECT_FALSE(result.value);
    EXPECT_EQ(diagnostic, result.diagnostics);
  }
}

/** JSON and YAML output represent the same C++ value. as_json and as_yaml
 * select the output format; deserialize accepts either format automatically. */
TEST(basics, serialize_record) {
  const basic_mapping::service source{
    "gateway",
    {"api.example.com", 443},
    {"public", "https"},
  };

  const std::string expected_json = R"(
{
  "name": "gateway",
  "upstream": {"host": "api.example.com", "port": 443},
  "tags": ["public", "https"]
}
)";

  const std::string expected_yaml = R"(
name: "gateway"
upstream:
  host: "api.example.com"
  port: 443
tags:
  - "public"
  - "https"
)";

  // Normalize formatting before comparing the expected and emitted documents.
  EXPECT_TRUE(same_document(expected_json, omni::ryml::as_json(source)));
  EXPECT_TRUE(same_document(expected_yaml, omni::ryml::as_yaml(source)));
}

// Supported scalars and vectors can be complete documents, without a record.
TEST(basics, scalar_and_sequence_roots) {
  EXPECT_EQ("42", omni::ryml::as_json(42));
  const omni::ryml::with_diagnostics_t scalar = omni::ryml::deserialize(
    omni::type<int>, "42");
  EXPECT_TRUE(scalar.value);
  if (scalar.value)
    EXPECT_EQ(42, *scalar.value);

  EXPECT_EQ("true", omni::ryml::as_json(true));
  const omni::ryml::with_diagnostics_t boolean = omni::ryml::deserialize(
    omni::type<bool>, "true");
  EXPECT_TRUE(boolean.value);
  if (boolean.value)
    EXPECT_TRUE(*boolean.value);

  EXPECT_EQ("0.5", omni::ryml::as_json(0.5));
  const omni::ryml::with_diagnostics_t real = omni::ryml::deserialize(
    omni::type<double>, "0.5");
  EXPECT_TRUE(real.value);
  if (real.value)
    EXPECT_DOUBLE_EQ(0.5, *real.value);

  const std::vector values{7, 42};
  EXPECT_TRUE(same_document("[7, 42]", omni::ryml::as_json(values)));
  EXPECT_TRUE(same_document("- 7\n- 42\n", omni::ryml::as_yaml(values)));
  const omni::ryml::with_diagnostics_t sequence = omni::ryml::deserialize(
    omni::type<std::vector<int>>, "[7, 42]");

  EXPECT_TRUE(sequence.value);
  if (sequence.value)
    EXPECT_EQ(values, *sequence.value);
}

/** Reflected enums use their declared names as strings in JSON and YAML.
 * Numeric values and strings without a declared name are rejected. */
TEST(basics, enum_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_mapping::status>, R"("busy")");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ(basic_mapping::status::busy, *result.value);
    EXPECT_EQ(R"("busy")", omni::ryml::as_json(*result.value));
  }

  const omni::ryml::with_diagnostics_t unknown = omni::ryml::deserialize(
    omni::type<basic_mapping::status>, R"("missing")");

  EXPECT_FALSE(unknown.value);
  EXPECT_FALSE(unknown.diagnostics.empty());
}

namespace variant_mapping {

struct event {
  std::variant<int, std::string> id;
  std::variant<std::string, basic_mapping::status> status;
  std::variant<std::vector<int>, basic_mapping::endpoint> target;
};

} // namespace variant_mapping

/** Variant fields need no discriminator when representations distinguish them.
 * Recognized enum names outrank strings, even with string declared first.
 * Writes use the active alternative without a tag. Other ambiguous forms fail
 * at compile time for now; overlapping forms need not preserve alternative
 * identity on round-trip. See `tests/variant_mapping.cpp` for numeric
 * selection. */
TEST(basics, variant_values) {
  const std::string json = R"({"id":7,"status":"busy","target":[1,2]})";
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<variant_mapping::event>, json);

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value) {
    EXPECT_TRUE(std::holds_alternative<int>(result.value->id));
    EXPECT_TRUE(std::holds_alternative<basic_mapping::status>(
      result.value->status));
    EXPECT_TRUE(std::holds_alternative<std::vector<int>>(result.value->target));
    EXPECT_TRUE(same_document(json, omni::ryml::as_json(*result.value)));
  }

  // Unrecognized enum names remain text; an object selects the endpoint record.
  const std::string other = R"({"id":"external","status":"custom",)"
    R"("target":{"host":"localhost","port":8080}})";
  const omni::ryml::with_diagnostics_t alternate = omni::ryml::deserialize(
    omni::type<variant_mapping::event>, other);

  EXPECT_TRUE(alternate.value) << alternate.diagnostics;
  if (alternate.value) {
    EXPECT_TRUE(std::holds_alternative<std::string>(alternate.value->id));
    EXPECT_TRUE(std::holds_alternative<std::string>(alternate.value->status));
    EXPECT_TRUE(std::holds_alternative<basic_mapping::endpoint>(
      alternate.value->target));
    EXPECT_TRUE(same_document(other, omni::ryml::as_json(*alternate.value)));
  }
}

namespace sequence_mapping {

struct batch {
  std::vector<policy_examples::measurement> readings;
  std::vector<std::vector<int>> groups;
};

} // namespace sequence_mapping

// Vectors can contain reflected records or further vectors.
TEST(basics, sequences) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<sequence_mapping::batch>,
    R"(
{
  "readings": [{"value": 7}, {"value": 42}],
  "groups": [[1], [], [2, 3]]
}
)");

  EXPECT_TRUE(result.value);
  if (result.value) {
    std::vector<int> values;
    for (const auto &reading : result.value->readings)
      values.push_back(reading.value);

    const std::vector expected_values{7, 42};
    const std::vector expected_groups{
      std::vector{1}, std::vector<int>{}, std::vector{2, 3}};
    EXPECT_EQ(expected_values, values);
    EXPECT_EQ(expected_groups, result.value->groups);
  }
}

namespace optional_mapping {

struct measurement {
  omni::compat::optional<int> value;
};

} // namespace optional_mapping

/** An optional field accepts a missing field or explicit null as no value.
 * A supplied invalid value remains an error; optional does not hide it.
 */
TEST(basics, optional_fields) {
  using namespace std::string_literals;

  const std::vector absent{"{}"s, R"({"value": null})"s};
  for (const auto &document : absent) {
    SCOPED_TRACE(document);
    const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
      omni::type<optional_mapping::measurement>, document);

    EXPECT_TRUE(result.value);
    if (result.value)
      EXPECT_FALSE(result.value->value);
  }

  const omni::ryml::with_diagnostics_t present = omni::ryml::deserialize(
    omni::type<optional_mapping::measurement>, R"({"value": 7})");

  EXPECT_TRUE(present.value);
  if (present.value) {
    EXPECT_TRUE(present.value->value);
    if (present.value->value) {
      EXPECT_EQ(7, *present.value->value);
    }
  }

  const omni::ryml::with_diagnostics_t invalid = omni::ryml::deserialize(
    omni::type<optional_mapping::measurement>, R"({"value": "bad"})");

  EXPECT_FALSE(invalid.value);
}

// Empty optional fields emit null by default; see advanced.keep_nulls.
TEST(basics, serialize_optional_fields) {
  const optional_mapping::measurement empty{omni::compat::nullopt};
  EXPECT_TRUE(same_document(R"({"value": null})", omni::ryml::as_json(empty)));
  EXPECT_TRUE(same_document("value: null", omni::ryml::as_yaml(empty)));

  const optional_mapping::measurement present{7};
  EXPECT_TRUE(same_document(R"({"value": 7})", omni::ryml::as_json(present)));
}

/** Empty optional sequence elements are omitted. Remaining elements keep their
 * order, so their output indices can differ from their original indices. */
TEST(basics, optional_sequence_elements) {
  const std::vector<omni::compat::optional<int>> values{
    7, omni::compat::nullopt, 0, omni::compat::nullopt,
  };

  EXPECT_TRUE(same_document("[7, 0]", omni::ryml::as_json(values)));
  EXPECT_TRUE(same_document("- 7\n- 0", omni::ryml::as_yaml(values)));
}

/** Key/value ranges map to objects. Unique keys follow duplicate policies;
 * non-unique ranges such as multimap retain every repeated name.
 * Keys may also be integers, Booleans, or reflected enums: JSON names remain
 * strings, such as `{"42":7}` or `{"busy":7}`. YAML accepts unquoted integer
 * and Boolean keys too. See `tests/associative_keys.cpp` for
 * conversion errors, decoded-key collisions, and deferred custom-key support. */
TEST(basics, key_value_ranges) {
  using namespace std::string_literals;

  const std::map source{
    std::pair{"first"s, 7}, std::pair{"second"s, 42}};
  const std::string json = R"({"first": 7, "second": 42})";
  EXPECT_TRUE(same_document(json, omni::ryml::as_json(source)));
  EXPECT_TRUE(same_document(json, omni::ryml::as_yaml(source)));
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<std::map<std::string, int>>, json);

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(source, *result.value);
}

namespace basic_customization {

struct my_integer { int value; };

} // namespace basic_customization
} // namespace

// Register one reader and writer per type. The callable form is available
// since C++14; the struct form below is its C++11 equivalent.
template <>
const auto omni::ryml::cp::to_type<basic_customization::my_integer> =
  [](omni::ryml::read_state_like auto state,
    ::ryml::ConstNodeRef node,
    omni::type_t<basic_customization::my_integer>)
    -> omni::ryml::with_diagnostics_t<basic_customization::my_integer> {
    return omni::ryml::map_integer_node(std::move(state),
      node,
      omni::type<decltype(basic_customization::my_integer::value)>)
      .transform([](std::integral auto value)
        -> basic_customization::my_integer {
        return {value};
      });
  };

template <>
const auto omni::ryml::cp::from_type<basic_customization::my_integer> =
  [](omni::ryml::write_state_like auto state,
    const basic_customization::my_integer &value) -> ::ryml::NodeRef {
    return omni::ryml::map_integral(std::move(state), value.value);
  };

namespace {

/** A wrapper need not map to an object. `cp::to_type` and `cp::from_type`
 * register its mappings globally; use one registration form per direction.
 * `.transform` wraps the decoded integer and keeps its diagnostics.
 * These callables use `map_integer_node` for integer checks and diagnostics
 * and `map_integral` for writing. `write_state_like` and `read_state_like`
 * identify each direction's state without its implementation parameters. The
 * generic signatures delay instantiation until called within reflected scope.
 * `advanced.custom_scalar_mapping_cpp11` shows the trait-based equivalent. */
TEST(basics, custom_scalar_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_customization::my_integer>, "42");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ(42, result.value->value);
    EXPECT_EQ("42", omni::ryml::as_json(*result.value));
  }
}

namespace basic_customization {

struct my_record {
  my_integer reading;
  std::string name;
};

} // namespace basic_customization
} // namespace

// Reader signature: (read_state_like, ConstNodeRef, T *)
//   -> with_diagnostics_t<monostate>.
// Exposition: spell out state forwarding; direct registration can reuse
// map_object_node itself. The generic destination delays metadata queries.
template <>
const auto omni::ryml::cp::to_type<basic_customization::my_record> =
  []<typename T>(omni::ryml::read_state_like auto state,
    ::ryml::ConstNodeRef node,
    T *into)
    -> omni::ryml::with_diagnostics_t<omni::compat::monostate> {
    // Forward the current state when delegating to another mapping.
    return omni::ryml::reflected_scope::map_object_node(
      std::move(state),
      node,
      into);
  };

template <>
const auto omni::ryml::cp::from_type<basic_customization::my_record> =
  omni::ryml::reflected_scope::map_record;

namespace {

/** A custom record mapping can delegate to `map_object_node` and `map_record`.
 * Member conversions still use their `cp::` registrations, so
 * `my_record::reading` uses the scalar mapping for `my_integer` shown above.
 * Built-in mappers are `final`; see `advanced.custom_scalar_mapping_cpp11`
 * for class registration by delegation. */
TEST(basics, custom_record_mapping) {
  const std::string document = R"({"reading": 7, "name": "sensor"})";
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_customization::my_record>, document);

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ(7, result.value->reading.value);
    EXPECT_EQ("sensor", result.value->name);
    EXPECT_TRUE(same_document(document, omni::ryml::as_json(*result.value)));
  }
}

namespace static_field_serialization {

struct settings {
  std::string name;
  static constexpr int revision = 1;
};

} // namespace static_field_serialization

/** `deserialize` and `serialize` expose the callable member `.select_mapping`.
 * It receives `(path, type<T>)` and returns the mapping for that position.
 * The path satisfies `schema_path`; the selected mapper receives the state.
 * Defaults delegate to `mapping_to_type` and `mapping_from_type`, respectively;
 * those dispatchers select a `cp::` registration or a built-in mapping.
 * `.fru_select_mapping` installs the callable itself as the new selector.
 * Use `omni::fn::over(f)` to transform an existing member, as in
 * `advanced.local_configuration` below.
 * Here it includes static data members for `settings`; other types keep the
 * default selection. Static members remain excluded from deserialization.
 * See `advanced.record_policy` for field selection and
 * `advanced.path_specific_mapping` for path-based customization.
 *
 * C++11 uses named callables and overloaded `operator()` instead of generic
 * lambdas and `if constexpr`. See `policy_examples::select_static_writer`
 * and `policy_examples::include_statics` in `../tests/mapping_policy.cpp`
 * for the selector and `.fru_policy` updater idioms. */
TEST(basics, in_place_mapping_customization) {
  using static_field_serialization::settings;

  constexpr auto serialize = omni::ryml::serialize.fru_select_mapping(
    []<typename T>(omni::ryml::schema_path auto path, omni::type_t<T> type) {
      if constexpr (std::is_same_v<T, settings>) {
        // Include static data members while still excluding functions.
        // See `advanced.record_policy` for `.filter_fields`.
        return omni::ryml::reflected_scope::map_record.fru_policy(
          omni::fn::over(
            [](omni::mapping::record_policy_like auto policy,
              const auto & /*unused*/) {
              return policy.fru_filter_fields(omni::fn::is_non_functional);
            }));
      } else {
        return omni::ryml::reflected_scope::fn::mapping_from_type(path, type);
      }
    });

  const settings value{.name = "api"};
  EXPECT_TRUE(same_document(R"({"name":"api"})",
    omni::ryml::serialize(value)));
  EXPECT_TRUE(same_document(R"({"name":"api","revision":1})",
    serialize(value)));

  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<settings>, R"({"name":"api"})");
  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_EQ("api", result.value->name);
}

/** `fru_config` returns a local deserializer. Wrapping the lambda in
 * `fn::over` passes the previous config and a const reference to the
 * deserializer. This update uses only the config and preserves its other
 * settings. This example allows unknown fields and captures an experimental
 * error limit from the calling scope. */
TEST(advanced, local_configuration) {
  const std::uint16_t limit = 2;
  // C++11 parameters: omni::ryml::config_t<> and const
  // omni::ryml::deserialize_t<> &.
  const auto deserialize = omni::ryml::deserialize.fru_config(omni::fn::over(
    [limit](omni::ryml::config_like auto s, const auto & /*unused*/) {
      s.error_policy.error_limit = limit;
      s.error_policy.unknown_fields = omni::json::unknown_policy::allow;
      return s;
    }));

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::measurement>,
    R"({"value": 7, "trace": true})");

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(7, result.value->value);

  EXPECT_TRUE(result.diagnostics.empty());
  EXPECT_EQ(2, deserialize.config.error_policy.error_limit);
  EXPECT_EQ(0, omni::ryml::deserialize.config.error_policy.error_limit);
  EXPECT_EQ(omni::json::unknown_policy::reject,
    omni::ryml::deserialize.config.error_policy.unknown_fields);
}

/** An explicitly configured callable can be constructed in one expression. */
TEST(advanced, explicit_configuration) {
#if defined(__cpp_deduction_guides) && 201907L <= __cpp_deduction_guides
  // GCC 10 needs the nested policy type for aggregate deduction.
  constexpr auto deserialize = omni::ryml::deserialize_t{
    .config = omni::ryml::config_t{
      .error_policy = omni::json::error_policy{
        .unknown_fields = omni::json::unknown_policy::allow,
      },
    },
  };
#else
  // Older Clang supports designated initialization without aggregate CTAD.
  constexpr auto deserialize = omni::ryml::deserialize_t<>{
    .config = omni::ryml::config_t<>{
      .error_policy = omni::json::error_policy{
        .unknown_fields = omni::json::unknown_policy::allow,
      },
    },
  };
#endif

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::measurement>,
    R"({"value": 7, "trace": true})");

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(7, result.value->value);

  EXPECT_TRUE(result.diagnostics.empty());
}

namespace keep_nulls_example {

struct response {
  std::optional<int> timeout;
  std::vector<std::optional<int>> samples;
};

} // namespace keep_nulls_example

/** `.config` on `serialize` and the tree builders controls empty optionals.
 * Defaults retain null object fields and omit empty array elements.
 * `.policy.keep_nulls` on `map_record` and `map_range` defaults to
 * `compat::monostate`, inheriting `.config`.
 * A `bool` or `compat::bool_constant` overrides it:
 * `true` keeps nulls, `false` omits them. Records control their fields; ranges
 * control their immediate elements or mapped values. Nested policies are
 * independent.
 * Empty roots remain null; quoted "null" remains a string. */
TEST(advanced, keep_nulls) {
  const keep_nulls_example::response source{
    .timeout = std::nullopt,
    .samples = {1, std::nullopt, 2},
  };
  const auto serialize = omni::ryml::serialize.fru_config(omni::fn::over(
    [](omni::ryml::serialize_config_t options, const auto & /*unused*/) {
      options.keep_null_fields = false;
      options.keep_null_elements = false;
      return options;
    }));

  EXPECT_TRUE(same_document(R"({"samples":[1,2]})", serialize(source)));

  // Retain empty fields in this record and preserve sample positions.
  const auto serialize_with_nulls = serialize.fru_select_mapping(
    []<typename T>(omni::ryml::schema_path auto path, omni::type_t<T> type) {
      if constexpr (std::is_same_v<T, keep_nulls_example::response>) {
        return omni::ryml::reflected_scope::map_record.fru_policy(
          omni::fn::over(
            [](omni::mapping::record_policy_like auto policy,
              const auto & /*unused*/) {
              return policy.fru_keep_nulls(true);
            }));
      } else if constexpr (std::is_same_v<T, std::vector<std::optional<int>>>) {
        return omni::ryml::map_range.fru_policy(omni::fn::over(
          [](omni::mapping::range_policy_like auto policy,
            const auto & /*unused*/) { return policy.fru_keep_nulls(true); }));
      } else {
        return omni::ryml::reflected_scope::fn::mapping_from_type(path, type);
      }
    });

  EXPECT_TRUE(same_document(R"({"timeout":null,"samples":[1,null,2]})",
    serialize_with_nulls(source)));
}

/** Unknown fields are rejected by default. allow ignores them; allow | warn
 * retains a warning. warn alone does not allow an unknown field.
 */
TEST(advanced, unknown_fields) {
  using omni::json::unknown_policy;
  const auto deserialize = omni::ryml::deserialize.fru_config(
    omni::fn::over([](omni::ryml::config_like auto s, const auto & /*unused*/) {
      s.error_policy.unknown_fields =
        unknown_policy::allow | unknown_policy::warn;
      return s;
    }));

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::measurement>,
    R"({"value": 7, "trace": true})");

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(7, result.value->value);

  EXPECT_EQ("/trace: warning: unknown field", result.diagnostics);
}

/** Duplicate fields are rejected by default. allow selects the first
 * occurrence; last selects the last and implies allow. Add warn to report them
 * when accepted. Discarded occurrences are not mapped; an invalid selected
 * occurrence does not fall back to a different occurrence.
 */
TEST(advanced, duplicate_fields) {
  using omni::json::duplicate_policy;
  const auto deserialize = omni::ryml::deserialize.fru_config(
    omni::fn::over([](omni::ryml::config_like auto s, const auto & /*unused*/) {
      s.error_policy.duplicates =
        duplicate_policy::last | duplicate_policy::warn;
      return s;
    }));

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::measurement>,
    R"({"value": 7, "value": 42})");

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(42, result.value->value);

  EXPECT_EQ("/value: warning: duplicate field", result.diagnostics);
}

namespace policy_examples {

struct two_readings {
  int first;
  int second;
};

} // namespace policy_examples

/** (Experimental) Collects multiple mapping errors.
 * error_limit counts errors that may be passed before stopping on the next.
 * Zero stops at the first error; one permits collecting two. Warnings do not
 * consume this budget, and increasing it never exposes an invalid value.
 */
TEST(advanced, error_limit) {
  const auto deserialize = omni::ryml::deserialize.fru_config(
    omni::fn::over([](omni::ryml::config_like auto s, const auto & /*unused*/) {
      s.error_policy.error_limit = 1;
      return s;
    }));

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::two_readings>,
    R"({"first": "bad", "second": "bad"})");

  EXPECT_FALSE(result.value);
  EXPECT_EQ("/first: expected integer, found scalar\n"
            "/second: expected integer, found scalar",
    result.diagnostics);
}

/** warning_limit is optional: unset means unlimited, zero fails on the first
 * warning. Exceeding it adds an error and prevents returning a value.
 */
TEST(advanced, warning_limit) {
  const auto deserialize = omni::ryml::deserialize.fru_config(
    omni::fn::over([](omni::ryml::config_like auto s, const auto & /*unused*/) {
      s.error_policy.unknown_fields =
        omni::json::unknown_policy::allow | omni::json::unknown_policy::warn;
      s.error_policy.warning_limit = 0;
      return s;
    }));

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::measurement>,
    R"({"value": 7, "trace": true})");

  EXPECT_FALSE(result.value);
  EXPECT_EQ("/trace: warning: unknown field\n/trace: warning limit exceeded",
    result.diagnostics);
}

/** map_by_schema maps an already parsed tree or subtree. Its diagnostics stay
 * structured for inspection or rendering; see `diagnostics.structured_issues`.
 * Keep the tree and its character storage alive while using borrowed values
 * or diagnostics. */
TEST(advanced, map_by_schema) {
  const auto tree = omni::ryml::core::parse("42");
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const omni::ryml::with_diagnostics_t result = omni::ryml::map_by_schema(
    omni::type<int>, *tree);

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.issues.empty());
  if (result.value)
    EXPECT_EQ(42, *result.value);
}

/** Fundamental values and string views use type tags and return structured
 * diagnostics. */
TEST(advanced, fundamental_mapping_results) {
  using omni::ryml::map_by_schema;

  const auto tree = omni::ryml::core::parse(
    R"({"boolean": true, "integer": 7, "real": 2.5, "text": "hello"})");
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const auto node = tree->crootref();
  const omni::ryml::with_diagnostics_t boolean = map_by_schema(
    omni::type<bool>, node["boolean"]);
  const omni::ryml::with_diagnostics_t integer = map_by_schema(
    omni::type<int>, node["integer"]);
  const omni::ryml::with_diagnostics_t natural = map_by_schema(
    omni::type<unsigned>, node["integer"]);
  const omni::ryml::with_diagnostics_t real = map_by_schema(
    omni::type<double>, node["real"]);
  const omni::ryml::with_diagnostics_t text = map_by_schema(
    omni::type<std::string>, node["text"]);
  const omni::ryml::with_diagnostics_t view = map_by_schema(
    omni::type<omni::compat::string_view>, node["text"]);

  EXPECT_EQ(true, boolean.value);
  EXPECT_EQ(7, integer.value);
  EXPECT_EQ(7U, natural.value);
  EXPECT_EQ(2.5, real.value);
  EXPECT_EQ("hello", text.value);
  EXPECT_EQ(omni::compat::string_view{"hello"}, view.value);

  const omni::ryml::with_diagnostics_t invalid = map_by_schema(
    omni::type<int>, node["text"]);

  EXPECT_FALSE(invalid.value);
  EXPECT_FALSE(invalid.diagnostics.issues.empty());
}

namespace basic_mapping {

struct measurement {
  explicit measurement(int initial): value(initial) {}
  int value;
};

} // namespace basic_mapping

/** (QoL) Maps into a record without requiring a default constructor.
 * The result holds a success marker (compat::monostate); the mapped value stays
 * in the supplied object. A failed mapping leaves its state unspecified.
 * @warning This overload supplies the root object. Member types without
 * default constructors require custom mappings; see
 * `basics.custom_record_mapping` and `advanced.mutating_record_mapping`. */
TEST(advanced, deserialize_into) {
  basic_mapping::measurement into{7};
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    &into, R"({"value": 42})");

  EXPECT_TRUE(result.value.has_value());
  EXPECT_TRUE(result.diagnostics.empty());
  EXPECT_EQ(42, into.value);
}

/** Inspect issue codes and field/index paths with the caller-owned tree.
 * node_id identifies the original node, including duplicate-key occurrences.
 * Keep the tree and its character storage alive while using these diagnostics.
 */
TEST(diagnostics, structured_issues) {
  const auto tree = omni::ryml::core::parse(R"({"value": "bad"})");
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const omni::ryml::with_diagnostics_t result = omni::ryml::map_by_schema(
    omni::type<policy_examples::measurement>, *tree);

  EXPECT_EQ(1U, result.diagnostics.issues.size());
  for (const auto &issue : result.diagnostics.issues) {
    EXPECT_EQ(omni::json::issue_code::unexpected_kind, issue.reason);
    EXPECT_EQ(omni::json::value_kind::integer, issue.expected);
    EXPECT_EQ(omni::json::value_kind::scalar, issue.actual);
    EXPECT_EQ("bad", tree->val(issue.node_id));
    EXPECT_EQ(1U, issue.path.size());
    for (const auto &segment : issue.path) {
      EXPECT_EQ("value", segment.field);
      EXPECT_FALSE(segment.index);
    }
  }
}

/** Render mapping diagnostics using their source tree.
 * Messages use RFC 6901 JSON Pointer paths, with <root> for a root-level issue.
 * These identify document locations; state.path() instead describes the C++
 * schema with paths such as root.upstream.port and [] for element types.
 * The default deserialize binding already returns these rendered messages.
 */
TEST(diagnostics, rendering) {
  const auto tree = omni::ryml::core::parse(R"({"value": "bad"})");
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const omni::ryml::with_diagnostics_t result = omni::ryml::map_by_schema(
    omni::type<policy_examples::measurement>, *tree);

  const std::string message =
    omni::ryml::render_diagnostics(*tree, result.diagnostics);

  EXPECT_EQ("/value: expected integer, found scalar", message);
  EXPECT_EQ(1U, result.diagnostics.issues.size());
}

/** Diagnostics can be application data rather than text alone. The configured
 * renderer receives the source tree and collected issues before the tree is
 * released. This example decorates the current renderer with an issue count.
 * fru_config and fru_transform_diagnostics immediately produce configured
 * copies; rendering happens when the resulting deserialize callable is used. */
TEST(diagnostics, custom_results) {
  struct summary {
    std::size_t issue_count;
    std::string message;
  };

  const auto deserialize = omni::ryml::deserialize.fru_config(omni::fn::over(
    [](omni::ryml::config_like auto options, const auto & /*unused*/) {
      return options.fru_transform_diagnostics(omni::fn::over(
        [](omni::ryml::render_diagnostics_t previous, const auto & /*unused*/) {
          return [previous](const ::ryml::Tree &tree,
                   omni::ryml::diagnostics report) {
            return summary{
              .issue_count = report.issues.size(),
              .message = previous(tree, report),
            };
          };
        }));
    }));

  const omni::ryml::with_diagnostics_t success = deserialize(
    omni::type<policy_examples::measurement>, R"({"value": 7})");

  EXPECT_TRUE(success.value);
  if (success.value)
    EXPECT_EQ(7, success.value->value);

  EXPECT_EQ(0U, success.diagnostics.issue_count);
  EXPECT_TRUE(success.diagnostics.message.empty());

  const omni::ryml::with_diagnostics_t failure = deserialize(
    omni::type<policy_examples::measurement>, R"({"value": "bad"})");

  EXPECT_FALSE(failure.value);
  EXPECT_EQ(1U, failure.diagnostics.issue_count);
  EXPECT_EQ("/value: expected integer, found scalar",
    failure.diagnostics.message);
}

// Accepted input conditions can produce warnings alongside a valid value.
TEST(diagnostics, valid_values_with_warnings) {
  const auto deserialize = omni::ryml::deserialize.fru_config(
    omni::fn::over([](omni::ryml::config_like auto s, const auto & /*unused*/) {
      s.error_policy.duplicates = omni::json::duplicate_policy::allow
        | omni::json::duplicate_policy::warn;
      return s;
    }));

  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<policy_examples::measurement>,
    R"({"value": 7, "value": 42})");

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(7, result.value->value);

  EXPECT_EQ("/value: warning: duplicate field", result.diagnostics);
}

namespace basic_customization {

struct my_cpp11_integer { int value; };

} // namespace basic_customization
} // namespace

// One C++11 equivalent: the same scalar mapping needs named operator() bodies.
template <>
struct omni::ryml::cp::to_type_t<basic_customization::my_cpp11_integer> {
  OMNI_CONSTRAINED_TEMPLATE((typename State),
    (omni::ryml::is_read_state<State>::value))
  auto operator()(State state,
    ::ryml::ConstNodeRef node,
    omni::type_t<basic_customization::my_cpp11_integer>) const
    -> omni::ryml::with_diagnostics_t<basic_customization::my_cpp11_integer> {
    return omni::ryml::map_integer_node(std::move(state),
      node,
      omni::type_t<decltype(basic_customization::my_cpp11_integer::value)>{})
      .transform(
        [](decltype(basic_customization::my_cpp11_integer::value) value)
          -> basic_customization::my_cpp11_integer { return {value}; });
  }
};

template <>
struct omni::ryml::cp::from_type_t<basic_customization::my_cpp11_integer> {
  OMNI_CONSTRAINED_TEMPLATE((typename State),
    (omni::ryml::is_write_state<State>::value))
  auto operator()(State state,
    const basic_customization::my_cpp11_integer &value) const
    -> ::ryml::NodeRef {
    return omni::ryml::map_integral(std::move(state), value.value);
  }
};

namespace {

/** Before C++14, specialize `cp::to_type_t` and `cp::from_type_t` instead of
 * variable templates. `my_cpp11_integer` uses the named callables above.
 *
 * Built-in mappers are `final`; class registrations delegate to them.
 * `.fru_` updates return the mapper's own type, possibly with new template
 * arguments, and would discard members added by a derived registration.
 * Mappers without `.fru_` members are also `final` so adding updates later
 * does not change the inheritance contract.
 * Stateless compositions can use an in-class `static constexpr` factory and
 * a `constexpr` local in `operator()` to require compile-time construction.
 * This needs no static data member or out-of-class definition in C++11. */
TEST(advanced, custom_scalar_mapping_cpp11) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type_t<basic_customization::my_cpp11_integer>{}, "42");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ(42, result.value->value);
    EXPECT_EQ("42", omni::ryml::as_json(*result.value));
  }
}

namespace basic_customization {

struct my_container { std::vector<int> values; };

} // namespace basic_customization
} // namespace

template <>
const auto omni::ryml::cp::to_type<basic_customization::my_container> =
  [](omni::ryml::read_state_like auto state,
    ::ryml::ConstNodeRef node,
    basic_customization::my_container *into)
    -> omni::ryml::with_diagnostics_t<omni::compat::monostate> {
    return omni::ryml::map_range_node(
      std::move(state),
      node,
      &into->values);
  };

template <>
const auto omni::ryml::cp::from_type<basic_customization::my_container> =
  [](omni::ryml::write_state_like auto state,
    const basic_customization::my_container &value) -> ::ryml::NodeRef {
    return omni::ryml::map_range(std::move(state), value.values);
  };

namespace {

/** A wrapper can use map_range_node and map_range for its container.
 * The built-in mappings handle insertion, element mapping, and diagnostics;
 * the specialization only exposes the wrapped container. */
TEST(advanced, custom_container_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_customization::my_container>, "[7, 42]");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    const std::vector expected{7, 42};
    EXPECT_EQ(expected, result.value->values);
    EXPECT_TRUE(same_document("[7, 42]", omni::ryml::as_json(*result.value)));
  }
}

namespace basic_customization {

struct my_string { std::string value; };

} // namespace basic_customization
} // namespace

template <>
const auto omni::ryml::cp::to_type<basic_customization::my_string> =
  [](omni::ryml::read_state_like auto state,
    ::ryml::ConstNodeRef node,
    basic_customization::my_string *into)
    -> omni::ryml::with_diagnostics_t<omni::compat::monostate> {
    return omni::ryml::map_string_node(std::move(state),
      node,
      &into->value);
  };

template <>
const auto omni::ryml::cp::from_type<basic_customization::my_string> =
  [](omni::ryml::write_state_like auto state,
    const basic_customization::my_string &value) -> ::ryml::NodeRef {
    return omni::ryml::map_string_like(std::move(state), value.value);
  };

namespace {

/** map_string_node and map_string_like provide the built-in string
 * mapping.
 * A wrapper can delegate to them using its stored string; custom string APIs
 * can instead adapt the shared string operations. */
TEST(advanced, custom_string_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<basic_customization::my_string>, R"("gateway")");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ("gateway", result.value->value);
    EXPECT_EQ(R"("gateway")", omni::ryml::as_json(*result.value));
  }
}

} // namespace

/** Shape compositors validate the node before invoking a custom conversion.
 * A callback can return `expected<T, issue>`,
 * `expected<T, input_range<issue>>`, or `with_diagnostics_t<T>`.
 * Errors with an explicit source node retain their
 * document path. Otherwise, paths are relative to the callback input node.
 * The resulting callable registers through `cp::to_type`, the customization
 * point for `map_by_schema`; `deserialize` uses the same registrations.
 * Value-producing callbacks are preferred. The exceptional pointer-only
 * callbacks appear after the value-producing examples below. */
namespace composed_integer {

struct my_int { int value; };

// `std::from_chars` is C++17. Earlier standards can use the node-only
// `core::parse_as_integral<int>(node)` and `.transform` its value to `my_int`.
// The enclosing `compose::map_integer_node` already validates the node kind.
auto parse(::ryml::ConstNodeRef node)
  -> omni::compat::expected<my_int, omni::ryml::issue> {
  int value{};
  const auto parsed = std::from_chars(node.val().begin(), node.val().end(),
    value);

  if (parsed.ec != std::errc{} || parsed.ptr != node.val().end())
    return omni::compat::unexpected{omni::ryml::issue{
      .reason = parsed.ec == std::errc::result_out_of_range
        ? omni::json::issue_code::out_of_range
        : omni::json::issue_code::invalid_scalar,
      .expected = omni::json::value_kind::integer,
      .actual = omni::json::value_kind::unknown,
      .path = {},
    }};

  return my_int{value};
}

} // namespace composed_integer

template <>
const auto omni::ryml::cp::to_type<composed_integer::my_int> =
  omni::ryml::compose::map_integer_node(composed_integer::parse);

/** A node-only conversion constructs my_int; map_integer_node checks the input
 * shape and adapts expected to the mapping result. Compare the direct
 * registration in basics.custom_scalar_mapping. */
TEST(advanced, composed_integer_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_integer::my_int>, "42");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_EQ(42, result.value->value);

  const omni::ryml::with_diagnostics_t wrong_shape = omni::ryml::deserialize(
    omni::type<composed_integer::my_int>, R"("42")");

  EXPECT_FALSE(wrong_shape.value);
  EXPECT_EQ("<root>: expected integer, found scalar",
    wrong_shape.diagnostics);
}

namespace composed_boolean {

struct feature_flag { bool enabled; };

} // namespace composed_boolean

template <>
const auto omni::ryml::cp::to_type<composed_boolean::feature_flag> =
  omni::ryml::compose::map_boolean_node([](::ryml::ConstNodeRef node)
    -> omni::compat::expected<composed_boolean::feature_flag,
      omni::ryml::issue> {
    // map_boolean_node has already checked the true/false spelling.
    return composed_boolean::feature_flag{
      *omni::ryml::core::parse_boolean({node.val().str, node.val().len})};
  });

/** map_boolean_node accepts Boolean scalars and constructs an application
 * flag. */
TEST(advanced, composed_boolean_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_boolean::feature_flag>, "true");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_TRUE(result.value->enabled);
}

namespace composed_real {

struct temperature { double celsius; };

} // namespace composed_real

template <>
const auto omni::ryml::cp::to_type<composed_real::temperature> =
  omni::ryml::compose::map_number_node(
    [](omni::ryml::read_state_like auto, ::ryml::ConstNodeRef node)
      -> omni::compat::expected<composed_real::temperature,
        omni::ryml::issue> {
      return omni::ryml::core::parse_as_floating_point<double>(node)
        .transform([](double value) -> composed_real::temperature {
          return {value};
        });
    });

/** A (state, node) callback reuses numeric conversion and returns expected.
 * map_number_node supplies the shape check and applies the caller's
 * policies. */
TEST(advanced, composed_real_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_real::temperature>, "21.5");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_DOUBLE_EQ(21.5, result.value->celsius);
}

namespace composed_string {

template <typename Text>
struct label { Text value; };

} // namespace composed_string

// C++14/17: use cp::to_type's Enable parameter with
// compat::enable_if_t<traits::is_string_like<Text>::value>.
template <typename Text>
  requires omni::traits::is_string_like<Text>::value
const auto omni::ryml::cp::to_type<composed_string::label<Text>> =
  omni::ryml::compose::map_string_node([](omni::ryml::read_state_like auto,
    ::ryml::ConstNodeRef node,
    omni::type_t<composed_string::label<Text>>)
    -> omni::compat::expected<composed_string::label<Text>,
      omni::ryml::issue> {
    return composed_string::label<Text>{omni::adapt::from_string(
      omni::type<Text>,
      omni::compat::string_view{node.val().str, node.val().len})};
  });

/** A template family uses a type tag to select its result type.
 * map_string_node checks the node before the callback constructs its value
 * through the shared string adapter. This example uses owning std::string
 * storage. */
TEST(advanced, composed_string_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_string::label<std::string>>, R"("gateway")");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_EQ("gateway", result.value->value);
}

namespace composed_arithmetic {

template <typename T>
struct number { T value; };

} // namespace composed_arithmetic

template <typename T>
  requires std::is_arithmetic_v<T>
const auto omni::ryml::cp::to_type<composed_arithmetic::number<T>> =
  omni::ryml::compose::map_arithmetic_node(
    [](omni::ryml::read_state_like auto state,
      ::ryml::ConstNodeRef node,
      omni::type_t<composed_arithmetic::number<T>>)
      -> omni::ryml::with_diagnostics_t<composed_arithmetic::number<T>> {
      return omni::ryml::map_arithmetic_node(std::move(state),
        node,
        omni::type<decltype(composed_arithmetic::number<T>::value)>)
        .transform([](auto value) -> composed_arithmetic::number<T> {
          return {value};
        });
    });

/** (state, node, type<T>) supports numeric template families.
 * with_diagnostics preserves the core conversion's complete diagnostics;
 * map_arithmetic_node accepts Boolean, integer, and real inputs. */
TEST(advanced, composed_arithmetic_mapping) {
  const omni::ryml::with_diagnostics_t integer = omni::ryml::deserialize(
    omni::type<composed_arithmetic::number<int>>, "42");

  EXPECT_TRUE(integer.value);
  EXPECT_TRUE(integer.diagnostics.empty());
  if (integer.value)
    EXPECT_EQ(42, integer.value->value);

  const omni::ryml::with_diagnostics_t real = omni::ryml::deserialize(
    omni::type<composed_arithmetic::number<double>>, "2.5");

  EXPECT_TRUE(real.value);
  EXPECT_TRUE(real.diagnostics.empty());
  if (real.value)
    EXPECT_DOUBLE_EQ(2.5, real.value->value);
}

/** A numeric template still validates the category required by its member. */
TEST(advanced, composed_arithmetic_shape_errors) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_arithmetic::number<int>>, "1.5");

  EXPECT_FALSE(result.value);
  EXPECT_EQ("<root>: expected integer, found scalar", result.diagnostics);
}

namespace composed_enum {

enum class mode { idle, active };

} // namespace composed_enum

template <>
const auto omni::ryml::cp::to_type<composed_enum::mode> =
  omni::ryml::compose::map_string_node([](::ryml::ConstNodeRef node)
    -> omni::compat::expected<composed_enum::mode, omni::ryml::issue> {
    if (node.val() == "standby")
      return composed_enum::mode::idle;

    if (node.val() == "running")
      return composed_enum::mode::active;

    return omni::compat::unexpected{omni::ryml::issue{
      .reason = omni::json::issue_code::invalid_scalar,
      .expected = omni::json::value_kind::string,
      .actual = omni::json::value_kind::unknown,
      .path = {},
    }};
  });

/** map_string_node checks for string input; the callback defines the
 * accepted names.
 * Here the protocol's names differ from the C++ enumerator names. */
TEST(advanced, composed_enum_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_enum::mode>, R"("running")");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_EQ(composed_enum::mode::active, *result.value);

  const omni::ryml::with_diagnostics_t unknown = omni::ryml::deserialize(
    omni::type<composed_enum::mode>, R"("paused")");

  EXPECT_FALSE(unknown.value);
  EXPECT_FALSE(unknown.diagnostics.empty());
}

namespace composed_range {

struct readings { std::vector<int> values; };

} // namespace composed_range

template <>
const auto omni::ryml::cp::to_type<composed_range::readings> =
  omni::ryml::compose::map_array_node([](omni::ryml::read_state_like auto state,
    ::ryml::ConstNodeRef node)
    -> omni::ryml::with_diagnostics_t<composed_range::readings> {
    composed_range::readings value{};
    omni::ryml::with_diagnostics_t mapped = omni::ryml::to_range_t{}(
      std::move(state),
      node,
      &value.values);

    return {
      .value = mapped.value
        ? omni::compat::make_optional(std::move(value)) : omni::compat::nullopt,
      .diagnostics = std::move(mapped.diagnostics),
    };
  });

/** map_array_node supplies the array check. The callback constructs its wrapper
 * and delegates element conversion to the built-in range mapping. */
TEST(advanced, composed_range_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_range::readings>, "[4, 8, 15]");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value)
    EXPECT_EQ((std::vector{4, 8, 15}), result.value->values);
}

namespace composed_optional {

struct limit { omni::compat::optional<int> value; };

} // namespace composed_optional

template <>
const auto omni::ryml::cp::to_type<composed_optional::limit> =
  omni::ryml::compose::map_value_node(
    [](omni::ryml::read_state_like auto state, ::ryml::ConstNodeRef node)
      -> omni::ryml::with_diagnostics_t<composed_optional::limit> {
      composed_optional::limit value{};
      omni::ryml::with_diagnostics_t mapped = omni::ryml::to_optional_like_t{}(
        std::move(state),
        node,
        &value.value);

      return {
        .value = mapped.value
          ? omni::compat::make_optional(std::move(value))
          : omni::compat::nullopt,
        .diagnostics = std::move(mapped.diagnostics),
      };
    });

/** map_value_node accepts null or a value. The callback supplies null's
 * meaning for its wrapper and delegates a present value's conversion. */
TEST(advanced, composed_optional_mapping) {
  const omni::ryml::with_diagnostics_t absent = omni::ryml::deserialize(
    omni::type<composed_optional::limit>, "null");

  EXPECT_TRUE(absent.value);
  EXPECT_TRUE(absent.diagnostics.empty());
  if (absent.value)
    EXPECT_FALSE(absent.value->value);

  const omni::ryml::with_diagnostics_t present = omni::ryml::deserialize(
    omni::type<composed_optional::limit>, "42");

  EXPECT_TRUE(present.value);
  EXPECT_TRUE(present.diagnostics.empty());
  if (present.value) {
    EXPECT_TRUE(present.value->value);
    if (present.value->value)
      EXPECT_EQ(42, *present.value->value);
  }
}

namespace composed_record {

struct inner { int value; };
struct outer { std::vector<inner> entries; };

} // namespace composed_record

template <>
const auto omni::ryml::cp::to_type<composed_record::inner> =
  omni::ryml::compose::map_object_node(
    [](omni::ryml::read_state_like auto state,
      ::ryml::ConstNodeRef node)
      -> omni::ryml::with_diagnostics_t<composed_record::inner> {
      composed_record::inner value{};
      // Bypass this registration for inner; its members keep their own lookup.
      omni::ryml::with_diagnostics_t mapped =
        omni::ryml::reflected_scope::map_object_node(
          std::move(state),
          node,
          &value);

      return {
        .value = mapped.value
          ? omni::compat::make_optional(
              composed_record::inner{std::max(0, value.value)})
          : omni::compat::nullopt,
        .diagnostics = std::move(mapped.diagnostics),
      };
    });

/** Only inner has a custom registration. Deserializing outer uses its
 * defaults, then selects that registration for each vector element. The
 * customization clamps negative readings to zero after field conversion.
 * map_object_node checks object input before the callback traverses inner's
 * fields. */
TEST(advanced, composed_record_mapping) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<composed_record::outer>,
    R"({"entries": [{"value": -7}, {"value": 42}]})");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ(2U, result.value->entries.size());
    if (result.value->entries.size() == 2) {
      EXPECT_EQ(0, result.value->entries[0].value);
      EXPECT_EQ(42, result.value->entries[1].value);
    }
  }

  const omni::ryml::with_diagnostics_t wrong_shape = omni::ryml::deserialize(
    omni::type<composed_record::outer>, R"({"entries": [7]})");

  EXPECT_FALSE(wrong_shape.value);
  EXPECT_EQ("/entries/0: expected object, found scalar",
    wrong_shape.diagnostics);
}

namespace mutating_scalar {

struct descriptor {
  int value;

  descriptor() = delete;
  explicit descriptor(int value): value(value) {}
};

} // namespace mutating_scalar

template <>
const auto omni::ryml::cp::to_type<mutating_scalar::descriptor> =
  omni::ryml::compose::map_integer_node([](::ryml::ConstNodeRef node,
    mutating_scalar::descriptor *into)
    -> omni::compat::expected<omni::compat::monostate, omni::ryml::issue> {
    auto decoded = composed_integer::parse(node);
    if (!decoded)
      return omni::compat::unexpected{std::move(decoded.error())};

    into->value = decoded->value;
    return omni::compat::monostate{};
  });

/** Exceptional pointer-only customization for an existing object with no
 * default constructor: (node, T*) -> expected<monostate, issue>.
 * No type<T> overload is synthesized. map_by_schema and deserialize prefer
 * value-producing type<T> overloads when available and assignable; T* is a
 * fallback, with no retry after a value-producing mapping fails.
 * Mapping errors leave the destination state unspecified. */
TEST(advanced, mutating_scalar_mapping) {
  mutating_scalar::descriptor into{7};
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    &into, "42");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  EXPECT_EQ(42, into.value);
}

namespace mutating_record {

struct settings {
  int port;

  settings() = delete;
  explicit settings(int port): port(port) {}
};

} // namespace mutating_record

template <>
const auto omni::ryml::cp::to_type<mutating_record::settings> =
  omni::ryml::compose::map_object_node(
    [](omni::ryml::read_state_like auto state,
      ::ryml::ConstNodeRef node,
      auto *into)
      -> omni::ryml::with_diagnostics_t<omni::compat::monostate> {
      return omni::ryml::reflected_scope::map_object_node(std::move(state),
        node,
        into);
    });

/** (state, node, T*) delegates field conversion with the current configuration
 * and counters. Mutation is useful here because settings has no default
 * constructor; it does not promise to append sequences or preserve nested
 * record state. Value-producing callbacks remain the preferred interface. */
TEST(advanced, mutating_record_mapping) {
  mutating_record::settings into{80};
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    &into, R"({"port": 443})");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  EXPECT_EQ(443, into.port);
}

namespace record_policy_example {

struct account {
  std::string name;
  std::string secret;
};

constexpr auto public_fields = omni::mapping::record_policy.fru_filter_fields(
  !omni::fn::field_name.equals(OMNI_META_STRING("secret")));

// Optional QoL: check before mapper instantiation to narrow compiler errors.
static_assert(omni::mapping::valid_record_policy(
  omni::type<account>, public_fields), "Invalid account policy");

} // namespace record_policy_example

template <>
const auto omni::ryml::cp::to_type<record_policy_example::account> =
  omni::ryml::reflected_scope::map_object_node.fru_policy(
    record_policy_example::public_fields);

template <>
const auto omni::ryml::cp::from_type<record_policy_example::account> =
  omni::ryml::reflected_scope::map_record.fru_policy(
    record_policy_example::public_fields);

/** `record_policy_t` configures field selection, aliases, validation,
 * defaults, and output null retention.
 * (QoL) `valid_record_policy(type<T>, policy)` checks names and callback
 * contracts before mapper instantiation, narrowing compiler errors.
 * Use it optionally in `static_assert` for a constant-evaluable policy.
 * `.fru_policy` attaches it to a record mapping. Both `cp::` registrations
 * share one policy: `secret` is neither emitted nor required on input.
 * The default `.filter_fields` is `fn::is_non_static && fn::is_non_functional`.
 * The Basics example drops the first check to emit static data members.
 * See `advanced.policy_aliases`, `advanced.field_validation`,
 * `advanced.record_validation`, and `advanced.keep_nulls`, or
 * \ref omni::mapping::record_policy_t for their contracts. */
TEST(advanced, record_policy) {
  const record_policy_example::account source{
    .name = "Ada",
    .secret = "session-token",
  };
  const std::string document = R"({"name": "Ada"})";

  EXPECT_TRUE(same_document(document, omni::ryml::serialize(source)));

  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<record_policy_example::account>, document);

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ("Ada", result.value->name);
    EXPECT_TRUE(result.value->secret.empty());
  }
}

namespace missing_defaults {

struct settings {
  unsigned retries = 3;
};

struct connection {
  int port = 8080;
  int retries = 3;
};

} // namespace missing_defaults

/** `.policy.defaults_by_name` supplies values for missing input fields;
 * pair each static C++ field name with a producer. `std::make_tuple` keeps
 * a single pair intact where `std::tuple{pair}` would unpack it.
 * Producers can be nullary (`[] { return 7U; }`) or take field metadata.
 * Supplied nulls and invalid input still fail normally; defaults undergo field
 * validation. An empty table preserves the normal missing-field rules. */
TEST(advanced, missing_field_defaults) {
  static constexpr auto defaults =
    std::make_tuple(std::pair{OMNI_META_STRING("retries"), [] { return 7U; }});

  const auto deserialize = omni::ryml::deserialize.fru_select_mapping(
    []<typename T>(omni::ryml::schema_path auto path, omni::type_t<T> type) {
      if constexpr (std::is_same_v<T, missing_defaults::settings>)
        return omni::ryml::reflected_scope::map_object_node.fru_policy(
          omni::fn::over(
            [](omni::mapping::record_policy_like auto policy,
              const auto & /*unused*/) {
              return policy.fru_defaults_by_name(defaults);
            }));
      else
        return omni::ryml::reflected_scope::fn::mapping_to_type(path, type);
    });
  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<missing_defaults::settings>, "{}");

  EXPECT_TRUE(result.value);
  if (result.value)
    EXPECT_EQ(7U, result.value->retries);
}

/** Register `reflected_scope::fn::from_member_initializer` in
 * `.defaults_by_name` to use a field's declared initializer when input is
 * missing. Here port is supplied; retries uses its declared 3, not `int{}`. */
TEST(advanced, member_initializer_defaults) {
  static constexpr auto defaults = std::make_tuple(std::pair{
    OMNI_META_STRING("retries"),
    omni::reflected_scope::fn::from_member_initializer,
  });

  const auto deserialize = omni::ryml::deserialize.fru_select_mapping(
    []<typename T>(omni::ryml::schema_path auto path, omni::type_t<T> type) {
      if constexpr (std::is_same_v<T, missing_defaults::connection>)
        return omni::ryml::reflected_scope::map_object_node.fru_policy(
          omni::fn::over(
            [](omni::mapping::record_policy_like auto policy,
              const auto & /*unused*/) {
              return policy.fru_defaults_by_name(defaults);
            }));
      else
        return omni::ryml::reflected_scope::fn::mapping_to_type(path, type);
    });
  const omni::ryml::with_diagnostics_t result = deserialize(
    omni::type<missing_defaults::connection>, R"({"port":9000})");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ(9000, result.value->port);
    EXPECT_EQ(3, result.value->retries);
  }
}

namespace policy_names {

enum class status { idle, busy };

struct task {
  std::string title;
  status state;
};

// Apply the same name changes to the reader and writer policies.
constexpr auto configure_record = omni::fn::over(
  [](omni::mapping::record_policy_like auto policy, const auto & /*unused*/) {
    return policy
      .fru_name_overrides(std::make_tuple(
        std::pair{OMNI_META_STRING("title"), OMNI_META_STRING("label")}))
      .fru_aliases_by_name(std::make_tuple(std::pair{
        OMNI_META_STRING("title"),
        std::tuple{OMNI_META_STRING("legacy")},
      }));
  });

constexpr auto configure_enum = omni::fn::over(
  [](omni::mapping::enum_policy_like auto policy, const auto & /*unused*/) {
    return policy.fru_name_overrides(std::make_tuple(
      std::pair{OMNI_META_STRING("busy"), OMNI_META_STRING("running")}));
  });

} // namespace policy_names

template <>
const auto omni::ryml::cp::to_type<policy_names::task> =
  omni::ryml::reflected_scope::map_object_node.fru_policy(
    policy_names::configure_record);

template <>
const auto omni::ryml::cp::from_type<policy_names::task> =
  omni::ryml::reflected_scope::map_record.fru_policy(
    policy_names::configure_record);

template <>
const auto omni::ryml::cp::to_type<policy_names::status> =
  omni::ryml::reflected_scope::map_node_to_enum.fru_policy(
    policy_names::configure_enum);

template <>
const auto omni::ryml::cp::from_type<policy_names::status> =
  omni::ryml::reflected_scope::map_enum.fru_policy(
    policy_names::configure_enum);

/** `.name_overrides` replaces primary input and output names.
 * Pair each C++ name with its replacement using `OMNI_META_STRING` tokens.
 * Policy keys remain C++ names: the alias `legacy` still belongs to `title`.
 * To also accept an overridden C++ spelling, add it as an alias explicitly. */
TEST(advanced, policy_names) {
  const omni::ryml::with_diagnostics_t result =
    omni::ryml::deserialize(omni::type<policy_names::task>,
      R"({"label": "Sync accounts", "state": "running"})");

  EXPECT_TRUE(result.value) << result.diagnostics;
  if (result.value) {
    EXPECT_EQ("Sync accounts", result.value->title);
    EXPECT_EQ(policy_names::status::busy, result.value->state);
    EXPECT_TRUE(
      same_document(R"({"label": "Sync accounts", "state": "running"})",
        omni::ryml::serialize(*result.value)));
  }
}

namespace policy_aliases {

enum class status { ready, busy };

struct task {
  std::string title;
  status state;
};

} // namespace policy_aliases

template <>
const auto omni::ryml::cp::to_type<policy_aliases::task> =
  omni::ryml::reflected_scope::map_object_node.fru_policy(omni::fn::over(
    [](omni::mapping::record_policy_like auto policy, const auto & /*unused*/) {
      return policy.fru_aliases_by_name(std::make_tuple(std::pair{
        OMNI_META_STRING("title"),
        std::tuple{OMNI_META_STRING("name")},
      }));
    }));

template <>
const auto omni::ryml::cp::to_type<policy_aliases::status> =
  omni::ryml::reflected_scope::map_node_to_enum.fru_policy(omni::fn::over(
    [](omni::mapping::enum_policy_like auto policy, const auto & /*unused*/) {
      return policy.fru_aliases_by_name(std::make_tuple(std::pair{
        OMNI_META_STRING("busy"),
        std::tuple{OMNI_META_STRING("working")},
      }));
    }));

/** Record and enum policies accept aliases through `.aliases_by_name`.
 * Entries pair a compile-time C++ name with an alias tuple;
 * overlapping names are rejected when the policy is instantiated.
 * `OMNI_META_STRING("busy")` works across standards; where class NTTPs are
 * supported, C++20 can spell it directly as `omni::nttp_string<"busy">{}`.
 * Here `name` supplies `title`, and `working` selects `status::busy`.
 * Aliases do not change output names. */
TEST(advanced, policy_aliases) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<policy_aliases::task>,
    R"({"name": "Sync accounts", "state": "working"})");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ("Sync accounts", result.value->title);
    EXPECT_EQ(policy_aliases::status::busy, result.value->state);
    EXPECT_TRUE(same_document(
      R"({"title": "Sync accounts", "state": "busy"})",
      omni::ryml::serialize(*result.value)));
  }
}

namespace policy_validation {

struct interval {
  int begin;
  int end;
};

struct schedule { std::vector<interval> windows; };

auto ordered(interval value)
  -> omni::compat::expected<interval, omni::ryml::issue> {
  if (value.end < value.begin)
    return omni::compat::unexpected{omni::ryml::core::make_issue(
      omni::json::issue_code::out_of_range,
      omni::json::value_kind::mapping, ::ryml::ConstNodeRef{})};

  return value;
}

} // namespace policy_validation

template <>
const auto omni::ryml::cp::to_type<policy_validation::interval> =
  omni::ryml::reflected_scope::map_object_node.fru_policy(omni::fn::over(
    [](omni::mapping::record_policy_like auto policy, const auto & /*unused*/) {
      return policy
        .fru_validate_fields(std::tuple{
          std::pair{
            OMNI_META_STRING("begin"),
            omni::fn::expect::non_negative && omni::fn::expect::max(100),
          },
          std::pair{OMNI_META_STRING("end"), omni::fn::expect::non_negative},
        })
        .fru_finalize(policy_validation::ordered);
    }));

/** `.validate_fields` pairs each field name with one validator.
 * Shared `fn::expect` checks return `expected<T, fn::expect::error>`; JSON/YAML
 * attaches the field's document path on failure. `min`/`max` are inclusive,
 * `gt`/`lt` strict; `in_range(low, high)` combines inclusive bounds.
 * `&&` stops on failure, `||` selects the first success, and `!` accepts a
 * rejected value. Alternatives and negation require copyable values and
 * discard rejected results; conjunction preserves accumulated diagnostics.
 * Custom validators return `expected<T, issue>` or `with_diagnostics_t<T>`.
 * Use `expect::all`/`any` for callbacks with the same result type. */
TEST(advanced, field_validation) {
  const omni::ryml::with_diagnostics_t valid = omni::ryml::deserialize(
    omni::type<policy_validation::interval>, R"({"begin": 1, "end": 3})");

  EXPECT_TRUE(valid.value);
  EXPECT_TRUE(valid.diagnostics.empty());
  if (valid.value) {
    EXPECT_EQ(1, valid.value->begin);
    EXPECT_EQ(3, valid.value->end);
  }

  const omni::ryml::with_diagnostics_t invalid = omni::ryml::deserialize(
    omni::type<policy_validation::interval>, R"({"begin": -1, "end": 3})");

  EXPECT_FALSE(invalid.value);
  EXPECT_EQ("/begin: \"-1\" is out of range", invalid.diagnostics);
}

/** `.finalize` checks the complete record after its fields pass validation.
 * It follows the same value-preserving result contract as field validators.
 * Here `ordered` checks the relation between `begin` and `end`, including
 * when an `interval` appears inside a sequence. */
TEST(advanced, record_validation) {
  const omni::ryml::with_diagnostics_t valid = omni::ryml::deserialize(
    omni::type<policy_validation::schedule>,
    R"({"windows": [{"begin": 1, "end": 3}]})");

  EXPECT_TRUE(valid.value);
  EXPECT_TRUE(valid.diagnostics.empty());
  if (valid.value) {
    EXPECT_EQ(1U, valid.value->windows.size());
    if (valid.value->windows.size() == 1U) {
      EXPECT_EQ(1, valid.value->windows.front().begin);
      EXPECT_EQ(3, valid.value->windows.front().end);
    }
  }

  const omni::ryml::with_diagnostics_t invalid = omni::ryml::deserialize(
    omni::type<policy_validation::schedule>,
    R"({"windows": [{"begin": 3, "end": 1}]})");

  EXPECT_FALSE(invalid.value);
  EXPECT_TRUE(invalid.diagnostics.starts_with("/windows/0:"));
}

namespace path_specific_mapping {

struct address {
  std::string street;
  std::string city;
};

struct contact {
  address home_address;
  address work_address;
};

} // namespace path_specific_mapping

/** `.select_mapping` receives a `schema_path` built from C++ field names:
 * `root.home_address` and `root.work_address` identify two uses of `address`.
 * Container values add `[]` independently of runtime keys and indices.
 * `path.str()` returns the compile-time string. `path.schema_parent` is the
 * containing record or range's type token: `omni::type<contact>` for both
 * addresses, or `omni::type<void>` at the root. Optionals are transparent.
 * `Path::schema_parent_t` gives the same type in a named path template.
 * `Path::enclosing_root_t` and `path.enclosing_root` describe the original
 * root; `type<T>` identifies the current value's type.
 *
 * This selector omits `street` only within `work_address`. The home address and
 * other types keep their default mappings. See `advanced.record_policy` for
 * `.filter_fields`. `if constexpr` requires C++17; lambda templates require
 * C++20. Earlier standards use named overloaded selectors, as in
 * `policy_examples::select_static_writer` in `../tests/mapping_policy.cpp`.
 * A selector can query `Path::str()` and use `compat::conditional_t` in its
 * return type when the path selects different mapper types. */
TEST(advanced, path_specific_mapping) {
  using path_specific_mapping::address;
  using path_specific_mapping::contact;

  constexpr auto serialize = omni::ryml::serialize.fru_select_mapping(
    []<typename T>(omni::ryml::schema_path auto path, omni::type_t<T> type) {
      if constexpr (std::is_same_v<T, address>
        && path.schema_parent == omni::type<contact>
        && path.str().starts_with("root.work_address")) {
        return omni::ryml::reflected_scope::map_record.fru_policy(
          omni::fn::over(
            [](omni::mapping::record_policy_like auto policy,
              const auto & /*unused*/) {
              return policy.fru_filter_fields(
                !omni::fn::field_name.equals(OMNI_META_STRING("street")));
            }));
      } else {
        return omni::ryml::reflected_scope::fn::mapping_from_type(path, type);
      }
    });

  const contact source{
    .home_address = {.street = "12 Oak Road", .city = "Cambridge"},
    .work_address = {.street = "8 Market Street", .city = "London"},
  };

  EXPECT_TRUE(same_document(R"(
{
  "home_address": {"street": "12 Oak Road", "city": "Cambridge"},
  "work_address": {"street": "8 Market Street", "city": "London"}
}
)", omni::ryml::serialize(source)));

  EXPECT_TRUE(same_document(R"(
{
  "home_address": {"street": "12 Oak Road", "city": "Cambridge"},
  "work_address": {"city": "London"}
}
)", serialize(source)));
}

namespace {
namespace tree_ownership {

struct reading {
  std::string label;
  omni::compat::optional<int> value;
};

} // namespace tree_ownership

/** as_ref_tree borrows existing strings; keep their storage alive and
 * unchanged while using the tree. as_owning_tree copies strings into
 * its arena so the tree can outlive the source. Both trees own their nodes
 * and generated scalar text. The returned trees can be edited before emission.
 */
TEST(advanced, tree_ownership) {
  const tree_ownership::reading source{"sensor", omni::compat::nullopt};
  const auto borrowed = omni::ryml::as_ref_tree(source);
  EXPECT_TRUE(same_document(R"({"label": "sensor", "value": null})",
    ::ryml::emitrs_json<std::string>(borrowed)));

  auto owning = omni::ryml::as_owning_tree(source);
  owning.rootref().remove_child("value");
  EXPECT_TRUE(same_document(R"({"label": "sensor"})",
    ::ryml::emitrs_json<std::string>(owning)));

  EXPECT_TRUE(same_document(R"({"label": "sensor"})",
    ::ryml::emitrs_yaml<std::string>(owning)));
}

/** map_by_schema borrows its input; the caller keeps the tree and character
 * storage alive while using borrowed values or rendering diagnostics.
 * A subtree can be mapped independently; diagnostic paths retain its
 * position in the document.
 */
TEST(advanced, borrowed_input) {
  const auto tree = omni::ryml::core::parse(R"({"entry": {"value": "bad"}})");
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const omni::ryml::with_diagnostics_t result = omni::ryml::map_by_schema(
    omni::type<policy_examples::measurement>, tree->crootref()["entry"]);

  EXPECT_FALSE(result.value);
  EXPECT_EQ("/entry/value: expected integer, found scalar",
    omni::ryml::render_diagnostics(*tree, result.diagnostics));
}

// Normalize either format to JSON text; report parse failures as test failures.
testing::AssertionResult same_document(std::string expected,
  std::string actual) {
  auto expected_tree = omni::ryml::core::parse(std::move(expected));
  if (!expected_tree)
    return testing::AssertionFailure() << "Invalid expected document: "
      << expected_tree.error();

  auto actual_tree = omni::ryml::core::parse(std::move(actual));
  if (!actual_tree)
    return testing::AssertionFailure() << "Invalid output: "
      << actual_tree.error();

  // Normalize container layout while preserving scalar quoting.
  for (auto *tree : {&*expected_tree, &*actual_tree}) {
    tree->rootref().set_style_conditionally(
      /*type_mask=*/::ryml::NOTYPE,
      /*rem_style_flags=*/::ryml::CONTAINER_STYLE,
      /*add_style_flags=*/::ryml::NOTYPE,
      /*recurse=*/true);
  }

  const std::string expected_json =
    ::ryml::emitrs_json<std::string>(*expected_tree);

  const std::string actual_json =
    ::ryml::emitrs_json<std::string>(*actual_tree);

  return expected_json == actual_json
    ? testing::AssertionSuccess()
    : testing::AssertionFailure() << "Expected: " << expected_json
      << "\nActual: " << actual_json;
}

} // namespace

// Tests: models, custom specializations, then test bodies.
namespace customization_mapping {

enum class status { ready, busy, null };

struct integer {
  int value;
};

// Adapt the engagement check without changing the optional type.
template <typename T>
struct optional_value {
  using value_type = T;

  bool engaged;
  T value;

  explicit operator bool() const { return this->engaged; }
  const T &operator*() const { return this->value; }
  void reset() { this->engaged = false; }
  void emplace(T value) {
    this->value = std::move(value);
    this->engaged = true;
  }
};

struct entry {
  int value;
  std::string name;
};

/** Only optional_record discovers this type; earlier calls cannot supply
 * metadata. */
struct optional_payload {
  int value;
};

struct optional_record {
  omni::compat::optional<optional_payload> item;
};

struct record {
  int count;
  std::vector<entry> entries;
  integer reading;
};

struct extended_values: std::vector<int> {
  int first;
  int second;
};

} // namespace customization_mapping

namespace omni {
namespace traits {
namespace cp {

// Adapt engagement; other operations use their member-based defaults.
template <typename T>
struct has_value<customization_mapping::optional_value<T>> {
  bool operator()(const customization_mapping::optional_value<T> &value) const {
    return static_cast<bool>(value);
  }
};

} // namespace cp
} // namespace traits

namespace ryml {

/** cp::to_type registers node-to-type mappings for map_by_schema and
 * deserialize. Custom readers specialize the callable variable
 * to_type<T> or the C++11-compatible to_type_t<T>; registering both is an
 * error.
 *
```
cp::to_type<T> :: {
  (state, node, type<T>) -> with_diagnostics<T>,
  (state, node, T*)      -> with_diagnostics<monostate>
}
```
 *
 * Either or both overloads may be provided; to_type_t<T>{} follows the same
 * contract. map_by_schema and deserialize prefer value production when its
 * result is assignable, without retrying T* after a mapping error.
 * Shape compositors above adapt simpler callbacks to this contract. Writers
 * register cp::from_type<T> or cp::from_type_t<T>; unregistered types use
 * defaults.
 *
 * read_state_like constrains a reader's state without naming its template
 * parameters. State is the first argument and carries the borrowed
 * configuration and accumulated error/warning counts. Delegate with the
 * current snapshot; paths are derived from source nodes when issues occur.
 * When combining child results, account for their issues before passing the
 * state to the next operation.
 * write_state_like constrains the writer's state, which carries the destination
 * and string storage policy. Same-node delegation forwards state unchanged.
 * Child writers retarget with `at(child)` and derive `field(meta)` or
 * `element()` state.
 * Before C++20, is_read_state<State> and is_write_state<State> provide the
 * corresponding Boolean traits; C++14 also provides their _v forms.
 *
 * The pointer-based examples below return with_diagnostics_t<monostate>:
 * an engaged value signals success, and diagnostics carry their issues.
 * When a customization uses metadata, keep its queries dependent on template
 * arguments so their bodies are instantiated after metadata is available.
 * Non-dependent metadata queries are checked too early. */
namespace cp {

// A configured record mapping can be registered without a wrapper.
template <>
const auto to_type<customization_mapping::record> =
  reflected_scope::map_object_node.fru_policy(omni::fn::over(
    [](omni::mapping::record_policy_like auto policy, const auto & /*unused*/) {
      return policy.fru_aliases_by_name(std::make_tuple(std::pair{
        OMNI_META_STRING("count"),
        std::tuple{OMNI_META_STRING("legacy_count")},
      }));
    }));

template <>
const auto from_type<customization_mapping::record> =
  reflected_scope::map_record;

template <>
const auto to_type<customization_mapping::status> =
  reflected_scope::map_node_to_enum.fru_policy(omni::fn::over(
    [](omni::mapping::enum_policy_like auto policy, const auto & /*unused*/) {
      return policy.fru_aliases_by_name(std::make_tuple(std::pair{
        OMNI_META_STRING("busy"),
        std::tuple{OMNI_META_STRING("working")},
      }));
    }));

template <>
const auto from_type<customization_mapping::status> =
  reflected_scope::map_enum;

/** Ad hoc: inheriting standard containers is discouraged. This custom mapping
 * needs the derived record's metadata as well as container iteration. */
template <>
struct reflect_as_root<customization_mapping::extended_values>:
    std::true_type {};

/** Record metadata describes the added fields; container adapters handle the
 * flat representation. The fields occupy its final two positions. */
template <>
struct to_type_t<customization_mapping::extended_values> {
  template <typename T, omni::ryml::read_state_like State>
  auto operator()(State context, ::ryml::ConstNodeRef node, T *into) const
    -> with_diagnostics_t<compat::monostate, diagnostics> {
    T values;
    omni::ryml::with_diagnostics_t result = map_range_node(
      context, node, &values);
    if (!result.value)
      return result;

    const auto binding = omni::meta_for<T>::bind(*into);
    const auto members = binding.accessible_data_members();
    const auto count = std::tuple_size<decltype(members)>::value;
    if (values.size() < count) {
      auto failure = detail::make_node_accumulator(context);
      failure.append(std::move(result));
      failure.report(core::make_issue(json::issue_code::out_of_range,
        json::value_kind::sequence,
        node));

      return std::move(failure).finish();
    }

    const auto tail = std::next(values.cbegin(), values.size() - count);
    members | fn::foldl(
      [](std::input_iterator auto from,
        omni::data_member_binding auto field) -> decltype(from) {
        field.set_value(*from);
        return std::next(from);
      },
      tail);
    into->assign(values.cbegin(), tail);
    return result;
  }
};

template <>
struct from_type_t<customization_mapping::extended_values> {
  template <typename T, omni::ryml::write_state_like State>
  auto operator()(State context, const T &value) const -> ::ryml::NodeRef {
    auto node = map_range(context, value);

    const auto binding = omni::meta_for<T>::bind(value);
    binding.accessible_data_members()
      | fn::each(
        [&node, context](omni::data_member_binding auto field) -> void {
          const auto state = context.at(node.append_child())
            .template field<T>(field.as_meta());
          const auto mapping = compat::invoke(context.select_mapping,
            state.path(), omni::type<typename decltype(field)::type>);
          mapping(state, field.value());
        });
    return node;
  }
};

template <>
struct to_type_t<customization_mapping::integer> {
  template <omni::ryml::read_state_like State>
  auto operator()(State context,
    ::ryml::ConstNodeRef node,
    customization_mapping::integer *into) const
    -> with_diagnostics_t<compat::monostate, diagnostics> {
    int converted{};
    omni::ryml::with_diagnostics_t result = map_integer_node(
      context, node, &converted);
    if (!result.value)
      return result;

    if (converted < 4 || 8 < converted) {
      auto failure = detail::make_node_accumulator(context);
      failure.append(std::move(result));
      failure.report(core::make_issue(json::issue_code::out_of_range,
        json::value_kind::integer,
        node));

      return std::move(failure).finish();
    }

    into->value = converted;
    return result;
  }
};

template <>
struct from_type_t<customization_mapping::integer> {
  template <omni::ryml::write_state_like State>
  auto operator()(State context,
    const customization_mapping::integer &value) const -> ::ryml::NodeRef {
    const auto mapping = compat::invoke(context.select_mapping,
      context.path(), omni::type<int>);
    return mapping(std::move(context), value.value);
  }
};

} // namespace cp
} // namespace ryml
} // namespace omni

namespace {

/** A custom scalar representation also applies to members and container
 * elements. The integer wrapper writes its contained number and checks its
 * application range when reading; records and vectors keep their defaults. */
TEST(customization_mapping, default_and_custom_adapters_round_trip) {
  const customization_mapping::record source{
    2,
    {{7, "first"}, {8, "second"}},
    {6},
  };

  const auto document = omni::ryml::as_json(source);
  EXPECT_TRUE(same_document(R"(
{
  "count": 2,
  "entries": [{"value": 7, "name": "first"},
              {"value": 8, "name": "second"}],
  "reading": 6
}
)",

    document));

  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<customization_mapping::record>, document);

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (!result.value)
    return;

  const auto &into = *result.value;
  EXPECT_EQ(source.count, into.count);
  EXPECT_EQ(source.reading.value, into.reading.value);
  EXPECT_EQ(source.entries.size(), into.entries.size());
  if (source.entries.size() == into.entries.size()) {
    for (std::size_t i = 0; i < source.entries.size(); ++i) {
      SCOPED_TRACE(i);
      EXPECT_EQ(source.entries[i].value, into.entries[i].value);
      EXPECT_EQ(source.entries[i].name, into.entries[i].name);
    }
  }
}

// Container mapping stays the same when insertion uses a different operation.
TEST(customization_mapping, standard_range_insertion) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<std::set<int>>, "[7, 4]");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_EQ((std::set<int>{4, 7}), *result.value);
    EXPECT_TRUE(same_document("[4, 7]", omni::ryml::as_json(*result.value)));
  }
}

/** Field aliases accept legacy documents while serialization keeps canonical
 * member names. Each entry pairs a canonical name with its alias tuple.
 * A present canonical name takes precedence; duplicate policies apply
 * among aliases when the canonical name is absent.
 * Alias sets must not overlap other members' names or aliases; policies reject
 * these collisions at compile time. */
TEST(customization_mapping, field_aliases) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<customization_mapping::record>,
    R"({"legacy_count": 2, "entries": [], "reading": 6})");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (!result.value)
    return;

  EXPECT_EQ(2, result.value->count);
  EXPECT_TRUE(same_document(R"({"count": 2, "entries": [], "reading": 6})",
    omni::ryml::as_json(*result.value)));

  const omni::ryml::with_diagnostics_t canonical = omni::ryml::deserialize(
    omni::type<customization_mapping::record>,
    R"(
{
  "count": 7,
  "legacy_count": "ignored",
  "entries": [],
  "reading": 6
}
)");

  EXPECT_TRUE(canonical.value);
  EXPECT_TRUE(canonical.diagnostics.empty());
  if (canonical.value)
    EXPECT_EQ(7, canonical.value->count);
}

/** Enum aliases accept alternative text without changing serialized enumerator
 * names. The configured enum compositor still rejects unknown text and values
 * whose node kind is not a string. */
TEST(customization_mapping, enum_aliases) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<customization_mapping::status>, R"("working")");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (!result.value)
    return;

  EXPECT_EQ(customization_mapping::status::busy, *result.value);
  EXPECT_EQ(R"("busy")", omni::ryml::as_json(*result.value));
}

struct extended_container_case {
  std::string name;
  customization_mapping::extended_values source;
  std::string document;
};

class extended_container_mapping:
    public testing::TestWithParam<extended_container_case> {};

/** Explicit record customization combines the inherited container contents with
 * the additional members: [base elements..., first, second]. Deserialization
 * restores the final values into those members rather than the base container.
 */
TEST_P(extended_container_mapping, appends_members_and_restores_them) {
  const auto &c = GetParam();
  EXPECT_TRUE(same_document(c.document, omni::ryml::as_json(c.source)));

  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<customization_mapping::extended_values>, c.document);

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (!result.value)
    return;

  EXPECT_EQ(static_cast<const std::vector<int> &>(c.source),
    static_cast<const std::vector<int> &>(*result.value));

  EXPECT_EQ(c.source.first, result.value->first);
  EXPECT_EQ(c.source.second, result.value->second);
}

INSTANTIATE_TEST_SUITE_P(flat_arrays,
  extended_container_mapping,
  testing::ValuesIn(std::vector<extended_container_case>{
    {"with_elements", {{1, 2}, 4, 8}, "[1, 2, 4, 8]"},
    {"empty_base", {{}, 4, 8}, "[4, 8]"},
  }),

  [](const testing::TestParamInfo<extended_container_case> &info) {
    return info.param.name;
  });

/** Schema paths use C++ field names even when custom writers append those
 * fields as array elements. Local selection can customize one such field.
 * For earlier-standard named selectors and compile-time path selection, see
 * the compatibility note above `TEST(advanced, path_specific_mapping)`. */
TEST(extended_container_mapping, customizes_appended_members_by_schema_path) {
  const auto serialize = omni::ryml::serialize.fru_select_mapping(
    []<omni::ryml::schema_path Path, typename T>(Path path,
      omni::type_t<T> type) {
      using parent = typename Path::schema_parent_t;
      if constexpr (std::is_same_v<parent,
        customization_mapping::extended_values>
        && std::is_same_v<T, int>
        && path.str().ends_with("root.first"))
        return [](omni::ryml::write_state_like auto state,
          const int &value) -> ::ryml::NodeRef {
          return omni::ryml::map_integral(std::move(state), value + 10);
        };
      else
        return omni::ryml::reflected_scope::fn::mapping_from_type(path, type);
    });

  const customization_mapping::extended_values source{{1, 2}, 4, 8};
  EXPECT_TRUE(same_document("[1, 2, 14, 8]", serialize(source)));
}

struct invalid_extended_container_case {
  std::string name;
  std::string document;
  customization_mapping::extended_values initial;
  omni::json::issue_code reason;
  std::string path;
};

class invalid_extended_container_mapping:
    public testing::TestWithParam<invalid_extended_container_case> {};

TEST_P(invalid_extended_container_mapping, rejects_invalid_contents) {
  const auto &c = GetParam();
  auto parsed = omni::ryml::core::parse(c.document);
  EXPECT_TRUE(parsed);
  if (!parsed)
    return;

  auto into = c.initial;
  const omni::ryml::with_diagnostics_t mapped = omni::ryml::map_by_schema(
    &into, *parsed);

  EXPECT_FALSE(mapped.value);
  EXPECT_EQ(static_cast<const std::vector<int> &>(c.initial),
    static_cast<const std::vector<int> &>(into));

  EXPECT_EQ(c.initial.first, into.first);
  EXPECT_EQ(c.initial.second, into.second);
  EXPECT_EQ(1U, mapped.diagnostics.issues.size());
  if (1U == mapped.diagnostics.issues.size()) {
    EXPECT_EQ(c.reason, mapped.diagnostics.issues.front().reason);
    EXPECT_EQ(c.path,
      omni::ryml::detail::render_path(mapped.diagnostics.issues.front().path));
  }
}

INSTANTIATE_TEST_SUITE_P(flat_arrays,
  invalid_extended_container_mapping,
  testing::ValuesIn(std::vector<invalid_extended_container_case>{
    {
      "missing_tail",
      "[7]",
      {{99}, 3, 6},
      omni::json::issue_code::out_of_range,
      "",
    },
    {
      "invalid_tail",
      R"([1, 2, 4, "bad"])",
      {{10, 20}, 5, 9},
      omni::json::issue_code::unexpected_kind,
      "/3",
    },
    {
      "invalid_prefix",
      R"(["bad", 4, 8])",
      {{}, 2, 7},
      omni::json::issue_code::unexpected_kind,
      "/0",
    },
  }),

  [](const testing::TestParamInfo<invalid_extended_container_case> &info) {
    return info.param.name;
  });

class customization_mapping_limits:
    public testing::TestWithParam<std::uint16_t> {};

// Enclosing mappers accumulate custom readers' issues and apply limits.
TEST_P(customization_mapping_limits,
  collects_default_and_custom_conversion_errors) {
  const auto map_by_schema =
    omni::ryml::map_by_schema.fru_config(omni::fn::over(
      [limit = GetParam()](omni::ryml::config_like auto options,
        const auto & /*unused*/) {
        options.error_policy.error_limit = limit;
        return options;
      }));

  const auto tree = omni::ryml::core::parse(R"(
{
  "count": 2,
  "entries": [{"value": "bad", "name": "first"}],
  "reading": 9
}
)");
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const omni::ryml::with_diagnostics_t result = map_by_schema(
    omni::type<customization_mapping::record>, *tree);

  EXPECT_FALSE(result.value);
  const auto &issues = result.diagnostics.issues;
  const std::size_t expected_errors = 0 == GetParam() ? 1 : 2;
  EXPECT_EQ(expected_errors, issues.size());
  if (!issues.empty()) {
    EXPECT_EQ(omni::json::issue_code::unexpected_kind, issues[0].reason);
    EXPECT_FALSE(issues[0].warning);
    EXPECT_EQ("/entries/0/value",
      omni::ryml::detail::render_path(issues[0].path));
  }

  if (2U == issues.size()) {
    EXPECT_EQ(omni::json::issue_code::out_of_range, issues[1].reason);
    EXPECT_FALSE(issues[1].warning);
    EXPECT_EQ("/reading", omni::ryml::detail::render_path(issues[1].path));
  }
}

INSTANTIATE_TEST_SUITE_P(error_limits,
  customization_mapping_limits,
  testing::Values(std::uint16_t{0}, std::uint16_t{2}));

struct optional_mapping_case {
  std::string name;
  std::string document;
  omni::compat::optional<int> initial;
  omni::compat::expected<omni::compat::optional<int>, omni::json::issue_code>
    expected;
};

class customization_optional_mapping:
    public testing::TestWithParam<optional_mapping_case> {};

/** Optional mapping updates a present value and resets on null. Conversion
 * failure preserves the existing destination and returns diagnostic issues. */
TEST_P(customization_optional_mapping, maps_nullable_values) {
  const auto &c = GetParam();
  auto parsed = omni::ryml::core::parse(c.document);
  EXPECT_TRUE(parsed);
  if (!parsed)
    return;

  auto into = c.initial;
  const omni::ryml::with_diagnostics_t mapped = omni::ryml::map_by_schema(
    &into, *parsed);

  EXPECT_EQ(bool(c.expected), bool(mapped.value));
  if (c.expected) {
    EXPECT_EQ(*c.expected, into);
    EXPECT_TRUE(mapped.diagnostics.issues.empty());

    EXPECT_TRUE(same_document(c.document, omni::ryml::as_json(into)));
  } else {
    EXPECT_EQ(c.initial, into);
    EXPECT_EQ(1U, mapped.diagnostics.issues.size());
    if (1U == mapped.diagnostics.issues.size())
      EXPECT_EQ(c.expected.error(), mapped.diagnostics.issues.front().reason);
  }
}

INSTANTIATE_TEST_SUITE_P(nullable,
  customization_optional_mapping,
  testing::ValuesIn(std::vector<optional_mapping_case>{
    {
      "present",
      "7",
      omni::compat::nullopt,
      omni::compat::optional<int>{7},
    },
    {"zero", "0", omni::compat::nullopt, omni::compat::optional<int>{0}},
    {"null", "null", 99, omni::compat::optional<int>{}},
    {
      "invalid_value",
      R"("bad")",
      99,
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unexpected_kind,
      },
    },
  }),

  [](const testing::TestParamInfo<optional_mapping_case> &info) {
    return info.param.name;
  });

/** Shared optional-operation adapters let a wrapper use the default optional
 * mapper without a serialization-specific registration. */
TEST(customization_mapping, user_optional_operations_reuse_mapping_adapters) {
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<customization_mapping::optional_value<int>>, "7");

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (result.value) {
    EXPECT_TRUE(bool(*result.value));
    EXPECT_EQ(7, **result.value);
    EXPECT_EQ("7", omni::ryml::as_json(*result.value));
  }
}

// Custom optional wrappers follow the same sequence omission rule.
TEST(customization_mapping, omits_empty_optional_sequence_elements) {
  const std::vector<customization_mapping::optional_value<int>> values{
    {true, 7},
    {false, 0},
    {true, 0},
  };

  EXPECT_TRUE(same_document("[7, 0]", omni::ryml::as_json(values)));
}

// The wrapper's value_type exposes its contained record for discovery.
TEST(customization_mapping, optional_record_uses_discovered_value_type) {
  const std::string document = R"({"item": {"value": 7}})";
  const omni::ryml::with_diagnostics_t result = omni::ryml::deserialize(
    omni::type<customization_mapping::optional_record>, document);

  EXPECT_TRUE(result.value);
  EXPECT_TRUE(result.diagnostics.empty());
  if (!result.value)
    return;

  EXPECT_TRUE(result.value->item);
  if (result.value->item)
    EXPECT_EQ(7, result.value->item->value);

  EXPECT_TRUE(same_document(document, omni::ryml::as_json(*result.value)));
}

// Default enum serialization uses the declared enumerator name.
TEST(customization_mapping, emits_enumerator_names) {
  EXPECT_EQ(R"("busy")",
    omni::ryml::as_json(customization_mapping::status::busy));
}

struct enum_mapping_case {
  std::string name;
  std::string input;
  omni::compat::expected<customization_mapping::status, omni::json::issue_code>
    expected;
};

class customization_enum_mapping:
    public testing::TestWithParam<enum_mapping_case> {};

/** Enum input must be string-valued and name a declared enumerator or a
 * configured alias. Quoting and explicit YAML tags distinguish strings from
 * plain numeric, boolean, and null scalars. */
TEST_P(customization_enum_mapping, accepts_only_declared_string_names) {
  const auto &c = GetParam();
  const auto tree = omni::ryml::core::parse(c.input);
  EXPECT_TRUE(tree);
  if (!tree)
    return;

  const omni::ryml::with_diagnostics_t result = omni::ryml::map_by_schema(
    omni::type<customization_mapping::status>, *tree);

  EXPECT_EQ(bool(c.expected), bool(result.value));
  if (c.expected) {
    if (result.value) {
      EXPECT_EQ(*c.expected, *result.value);
    }

    EXPECT_TRUE(result.diagnostics.issues.empty());
  } else {
    const auto &issues = result.diagnostics.issues;
    EXPECT_EQ(1U, issues.size());
    if (1U == issues.size()) {
      EXPECT_EQ(c.expected.error(), issues.front().reason);
      EXPECT_EQ(omni::json::value_kind::string, issues.front().expected);
    }
  }
}

INSTANTIATE_TEST_SUITE_P(strings,
  customization_enum_mapping,
  testing::ValuesIn(std::vector<enum_mapping_case>{
    {"json", R"("ready")", customization_mapping::status::ready},
    {"yaml", "busy", customization_mapping::status::busy},
    {"quoted_null", R"("null")", customization_mapping::status::null},
    {"tagged_string", "!!str null", customization_mapping::status::null},
    {
      "unknown_name",
      R"("missing")",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unknown_enum_value,
      },
    },
    {
      "quoted_number",
      R"("7")",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unknown_enum_value,
      },
    },
    {
      "number",
      "7",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unexpected_kind,
      },
    },
    {
      "boolean",
      "true",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unexpected_kind,
      },
    },
    {
      "null",
      "null",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unexpected_kind,
      },
    },
    {
      "mapping",
      "{}",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unexpected_kind,
      },
    },
    {
      "sequence",
      "[]",
      omni::compat::unexpected<omni::json::issue_code>{
        omni::json::issue_code::unexpected_kind,
      },
    },
  }),

  [](const testing::TestParamInfo<enum_mapping_case> &info) {
    return info.param.name;
  });

} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif

// TODO: Define global default-config customization. For now, use fru_config
// or construct a callable with its config member initialized.

// TODO: [high] Add cases for records with ryml::Tree data members, retaining
// subtrees whose value types are not known at compile time.
// Probably use OMNI_SKIP_METADATA(::ryml::Tree), guarded by OMNI_TOOL_RUN,
// to avoid reflecting the backend implementation.
// TODO: [high] Add an extensible-record case with three differently typed data
// members (e.g. string, int, bool) and an additional_properties map. Map known
// object keys to their members and collect the remaining entries in
// std::map<std::string, ryml::Tree> additional_properties. Also cover a
// string-valued map when all additional values are strings.

// TODO: [high] Define representations for non-string keys and which range
// constraints can be expressed by JSON Schema. uniqueItems compares whole
// entries, not just keys. Ordered ranges can sort during insertion without
// requiring sorted input.
