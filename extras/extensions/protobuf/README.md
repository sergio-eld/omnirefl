# Protobuf proof of concept

```cpp
auto bytes = omni::protobuf::serialize(value);
if (bytes) {
  auto decoded = omni::protobuf::deserialize<packet>(*bytes);
}
auto schema = omni::protobuf::render_proto<packet>();
```

`serialize` and `deserialize` return `compat::expected<result, std::string>`.
The runtime implementation uses no Google libraries and supports C++11 without
exceptions. Use the `protobuf` CMake component and link `omni::protobuf`.
The [example](examples/main.cpp) prints the generated proto3 schema and maps a
record containing scalars, an enum, a nested record, repeated values, and a map.

Fields receive numbers 1, 2, ... in reflected public-field order. Reordering or
removing fields changes this wire contract. TODO: consider explicit stable IDs,
a field-name hash with collision handling, and reserved field numbers.

The decoder accepts packed and unpacked numeric repetitions, merges nested
messages, appends repeated values, keeps the last singular/map entry, and skips
unknown fields. Lengths are checked before access or allocation; nested messages
are limited to 64 levels. Omitted fields retain the defaults of `Record{}`.

This is not a complete protobuf implementation. Groups, extensions, oneofs,
custom field numbering, zig-zag `sint` types, and a bytes/string distinction are
not implemented. Strings must contain valid UTF-8; validating that constraint is
still TODO, as is range validation for C++ integer fields narrower than their
protobuf type. Schema generation currently assumes ordinary non-template records,
valid protobuf field names, and enum values representable as protobuf int32.

[Tests](tests/test.cpp) include published wire bytes and malformed input. When
`protoc` and a pkg-config-discoverable protobuf development package are present,
the build renders the schema, generates real Google C++, and verifies both
serialization directions. Those dependencies belong only to the independent
oracle; current Google headers use C++17 while the mapping tests also run in
C++11. Missing oracle dependencies produce a configuration warning.
