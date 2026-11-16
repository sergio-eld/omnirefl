# CBOR proof of concept

```cpp
auto bytes = omni::cbor::serialize(value);
if (bytes) {
  auto decoded = omni::cbor::deserialize(omni::type<document>, *bytes);
}
```

Both operations return `compat::expected<result, std::string>`. Use the `cbor`
CMake component and link `omni::cbor`. C++11 uses `omni::type_t<T>{}` instead
of the `omni::type<T>` variable template. The implementation supports C++11 without
exceptions and has no CBOR-library dependency.

Records become maps keyed by public field names. Supported values include
integers, booleans, floats, enums as their underlying integers, UTF-8 strings,
explicit `omni::cbor::bytes`, optional values, nested records, vectors, and maps.
The [guide](guide/main.cpp) introduces decoding results, binary/text values,
optional fields, and explicit core calls. It uses C++20 for brevity; the interface
remains C++11-compatible. The [example](examples/main.cpp) demonstrates a nested document.

The decoder consumes one complete document, checks lengths before reading or
allocating, and limits nesting to 64 levels. Missing fields retain `Record{}`
defaults, unknown fields are skipped, duplicate map keys keep the last value,
and invalid present values are errors. Text strings are validated as UTF-8.

This initial subset supports definite-length containers. Indefinite-length
items and semantic tags on mapped fields are not implemented. Output preserves
the C++ float width; input accepts half, single, and double precision. Canonical
encoding, schema-specific validation, and configurable mapping policies remain
outside this proof of concept.

[Tests](tests/main.cpp) cover wire examples, malformed input, and independent
round trips in both directions with libcbor. That oracle is enabled when its
development package is discoverable through pkg-config; otherwise CMake emits a
warning. libcbor is never linked into the extension itself.
