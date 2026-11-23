# CBOR mapping

Map reflected C++ records and nested values to CBOR without a CBOR-library
runtime dependency. The interface supports C++11 and later; examples use C++20.

```cpp
const auto bytes = omni::cbor::serialize(value);
if (bytes) {
  const auto decoded = omni::cbor::deserialize(omni::type<document>, *bytes);
  // Before C++14: omni::type_t<document>{}.
}
```

Both operations return `compat::expected<result, std::string>`. Results and
errors own their storage; input bytes are borrowed only during deserialization.
Use the optional `cbor` CMake component and link `omni::cbor`:

```cmake
find_package(omnirefl CONFIG REQUIRED COMPONENTS cbor)
target_link_libraries(app PRIVATE omni::cbor)
omni_reflected_target(app)
```

Records become maps keyed by canonical C++ field names. Supported values include
integers, booleans, floats, enums as underlying integers, UTF-8 strings, explicit
`omni::cbor::bytes`, optional values, nested records, vectors, and maps. Static
members and functions are excluded.

Each operation binds a `.strategy_for` selector returning that record type's
shared `mapping::record_strategy_t`. Configure it through `.tdm_strategy_for` or
C++20 designated initialization, and reuse the same selector for reading and
writing. Shared filtering, aliases, field validation, and record finalization
apply to nested records too. Filtered keys are skipped on input; canonical
names remain on output. Borrowed strategy names must outlive their use.

The decoder consumes one complete document, checks lengths before reading or
allocating, and limits nesting to 64 levels. Omitted fields retain their
`Record{}` member defaults. Present nested maps start with their nested type's
own defaults; selected writable field types must support value initialization.
Identical duplicate keys replace the previous value, including
nested records; unknown keys are skipped. Distinct spellings resolving to the
same selected writable field report an alias conflict. This is the mapper's
conflict policy, not a universal CBOR duplicate-key rule. Nonassignable fields
retain defaults without individual validation.

Structural/type decoding failures remain errors even if a later value could
replace that occurrence. Expected-returning shared validators instead check
only surviving values after the complete root has decoded, including omitted
defaults. They preserve values; string-like errors become owned diagnostics.
Optionals recurse only when engaged, while an optional field's own validator
can check absence. Serialization does not run these validators.

The [executable guide](guide/main.cpp) teaches default calls, binary/text values,
shared strategies, alias conflicts, and nested validation. Its C++20 examples
include C++11 alternatives. The [example](examples/main.cpp) demonstrates a
nested document. [Strategy tests](tests/strategy.cpp) exercise the C++11 baseline,
known wire bytes, replacement semantics, and validation.

This subset supports definite-length items. Indefinite-length items and semantic
tags on mapped fields are not implemented. Output preserves the C++ float
width; input accepts half, single, and double precision. Canonical encoding,
custom byte mappings, diagnostics-bearing validator results, and configurable
recovery policies require further contracts.

The test build checks both directions against independent libcbor when its
development package is discoverable through pkg-config in a native build;
otherwise CMake emits a warning. That oracle also inspects customized filtered
output. libcbor is never linked into the extension itself.
