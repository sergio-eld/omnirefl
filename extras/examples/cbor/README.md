# Experimental CBOR example

The API may change. The headers and CMake configuration ship with this
example, outside the installed Omnirefl components.

Map reflected C++ records and nested values to CBOR without a CBOR-library
runtime dependency. The interface supports C++11 and later. The guide uses C++20.

```cpp
const auto bytes = omni::cbor::serialize(value);
if (bytes) {
  const auto decoded = omni::cbor::deserialize(omni::type<document>, *bytes);
  // Before C++14: omni::type_t<document>{}.
}
```

Serialization returns `compat::expected<std::vector<std::uint8_t>, std::string>`.
Deserialization returns `compat::expected<Record, std::string>`. It borrows
the input for the call. Pass a contiguous byte buffer, `std::string`, or
`compat::string_view` (`std::string_view` in C++17 and later). Each input
provides its length, preserving embedded zero bytes.

The reader uses `std::span` when available. CMake fetches the header-only
[TCB Span](https://github.com/tcbrindle/span) fallback for older libraries.

Fields satisfying `omni::traits::byte_array_like` (the `omni::traits::is_byte_array<T>` trait
before C++20) encode as byte strings. These include vectors, arrays and spans
of `std::uint8_t` or `std::byte`. Decode into `std::vector` or an exact-size
`std::array` to own the result. Spans can supply input and fields to serialize.
Other vectors such as `std::vector<int>` encode as arrays. A `std::string`
field represents UTF-8 text.

Add this example directory and your Omnirefl installation to
`CMAKE_PREFIX_PATH` to use the source package in your project.

```cmake
find_package(omnirefl_cbor CONFIG REQUIRED)
target_link_libraries(app PRIVATE omni::cbor)
omni_reflected_target(app)
```

To build the C++11 example and the guide, copy this directory and run

```sh
cmake -S /path/to/cbor -B build -DCMAKE_PREFIX_PATH=/path/to/omnirefl
cmake --build build
ctest --test-dir build
```

CMake skips the guide if the compiler lacks its C++20 features. The guide
fetches nlohmann JSON 3.11.3 to generate and read independent CBOR documents.
Applications linking `omni::cbor` do not need that dependency.

Records become maps keyed by C++ field names by default. Supported values include
integers, booleans, floats, enums as underlying integers, UTF-8 strings, byte
strings, optional values, nested records, vectors, and maps. Static
members and functions are excluded. Map keys may be integral, enum, or UTF-8
string values. Decoding an enum requires reflection metadata and a fixed
underlying type.

Each operation binds a `.select_policy` selector returning that record type's
shared `mapping::record_policy_t`. Configure it through `.tdm_select_policy` or
C++20 designated initialization, and reuse the same selector for reading and
writing. Shared filtering, aliases, field validation, and record finalization
apply to nested records too. The writer omits filtered fields.
The reader rejects unknown keys, including filtered fields, by default.
Pass `omni::cbor::unknown_policy::allow` as the third argument to
`deserialize` to skip them throughout the document.

* `name_overrides` sets the primary input and output key. To keep accepting a
  replaced C++ name, include it in `aliases_by_name`. Both tables use static
  string tokens and refer to fields by their C++ names.
* `defaults_by_name` supplies missing values before validation. Explicit nulls
  and invalid inputs never trigger a default producer.
* Empty optional fields encode as null by default. Set `keep_nulls` to false
  to omit them from the map.

The decoder consumes one complete document, checks lengths before reading or
allocating, and limits nesting to 64 levels. Other omitted fields retain their
`Record{}` member defaults. Present nested maps start with their nested type's
own defaults; selected writable field types must support value initialization.
Identical duplicate keys replace the previous value, including
nested records. Distinct spellings resolving to the
same selected field report an alias conflict. This is the mapper's
conflict policy, not a universal CBOR duplicate-key rule. Nonassignable fields
retain defaults without individual validation.

Structural/type decoding failures remain errors even if a later value could
replace that occurrence. Expected-returning shared validators instead check
only surviving values after the complete root has decoded, including omitted
defaults. The mapper reports built-in expectation failures by field and preserves
custom string-like errors as owned diagnostics.
Optionals recurse only when engaged, while an optional field's own validator
can check absence. Serialization does not run these validators.

The [executable guide](guide/main.cpp) teaches default calls, binary/text values,
key renaming, input aliases, field filtering, and nested validation.
It points to C++11 alternatives. The [example](examples/main.cpp) shows how the same
two bytes encode as UTF-8 text and binary data.
[Policy tests](tests/policy.cpp) exercise the C++11 baseline,
known wire bytes, replacement semantics, and validation.

This subset supports definite-length items. Indefinite-length items and semantic
tags on mapped fields are not implemented. Output preserves the C++ float
width; input accepts half, single, and double precision. Canonical encoding,
custom byte mappings, diagnostics-bearing validator results, and configurable
recovery policies require further contracts.

The test build checks both directions against independent libcbor when its
development package is discoverable through pkg-config in a native build;
otherwise CMake emits a warning. That oracle also inspects customized filtered
output. libcbor is never linked into the mapper itself.

## CDDL schemas

Call `write.render_cddl(omni::type<Record>)` and
`read.render_cddl(omni::type<Record>)` on the configured serializer and
deserializer. Both return `compat::expected<std::string, std::string>`.
The first rule, `root`, describes the document. Nested records share numbered
rules. See `advanced.cddl` in the [guide](guide/main.cpp).

* Output uses the primary keys and requires every selected field, except
  empty optionals omitted under `keep_nulls = false`.
* Input permits missing fields. Each key accepts its primary spelling or
  one alias. The default map is closed. Passing `unknown_policy::allow` to
  both the reader and its renderer permits additional text keys.
* Integer ranges follow the C++ type, including enum underlying types.
  Input includes integral `fn::expect` bounds and their conjunctions, such
  as `non_negative` and `in_range`. Output skips validation.
* CDDL describes data items. It does not perform initialization, arbitrary
  validation, or record finalization. The decoder additionally checks
  wire lengths, nesting depth, floating-point overflow, and bit-field fit.
  Known integral bit-field widths also narrow the schema range.
  Duplicate occurrences of the same key are a decoder concern.

To run the optional independent schema check, install the Ruby
[cddl tool](https://rubygems.org/gems/cddl) before configuring a native build
(tested with `gem install cddl -v 0.12.14`, plus `gem install base64` on
Ruby 3.4). Run `ctest --test-dir build -R cbor.guide.cddl --output-on-failure`.
It validates the writer's bytes and independently encoded maps against all
three schemas, including rejected alias conflicts and type mismatches.

The writer declares `float32` or `float64` according to its encoding.
Ruby cddl 0.12.14 re-encodes a decoded float to infer its width. It can
reject a correctly encoded double such as `1.5` that also fits in fewer
bytes. Inspect the original CBOR bytes when checking float width.
