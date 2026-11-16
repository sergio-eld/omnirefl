# Protobuf mapping proof of concept

Map reflected records to Protobuf wire bytes and back without a Google runtime.
The interface supports C++11 and later:

```cpp
const auto bytes = omni::protobuf::serialize(value);
if (bytes) {
  const auto decoded = omni::protobuf::deserialize(omni::type<packet>, *bytes);
  // Before C++14: omni::type_t<packet>{}.
}
const auto schema = omni::protobuf::render_proto(omni::type<packet>);
```

`serialize` and `deserialize` return `compat::expected<result, std::string>`.
Returned values and diagnostic strings own their storage. Input bytes are
borrowed only during deserialization. The same functions are available in
`omni::protobuf::core`; no configuration is hidden in convenience bindings.

The [executable guide](guide/main.cpp) introduces records, results, repeated
fields, unknown fields, and matching proto3 schema generation. Its examples use
C++20 for brevity. The [mapping tests](tests/mapping.cpp) exercise the C++11
baseline, published wire bytes, and malformed input.

The optional component resolves compatibility dependencies when requested:

```cmake
find_package(omnirefl CONFIG REQUIRED COMPONENTS protobuf)
target_link_libraries(app PRIVATE omni::protobuf)
omni_reflected_target(app)
```

Fields receive numbers 1, 2, ... in accessible non-static member declaration
order. Reordering or removing fields changes the wire contract. Stable explicit
IDs and reserved field numbers are not implemented yet.

The decoder interprets wire fields against the reflected record schema. The
wire format itself cannot distinguish a string, embedded message, or packed
repetition from a length-delimited payload alone. Packed and unpacked numeric
repetitions are accepted; nested messages merge, repetitions append, later
singular/map entries win, and unknown fields are skipped. Omitted fields retain
`Record{}` defaults. Nested messages are limited to 64 levels.

Groups, extensions, oneofs, zig-zag `sint` types, and a bytes/string distinction
are not implemented. UTF-8 validation and range checks for narrow C++ integer
fields remain incomplete. Schema generation assumes ordinary non-template
records, valid protobuf field names, and int32-representable enum values.
Custom type mappings are not yet configurable.

When `protoc` and a pkg-config-discoverable protobuf development package are
available in a native build, an independent oracle generates real Google C++
and verifies both serialization directions. Only that oracle links the Google
runtime. Its C++17 requirement does not change the mapper's C++11 baseline;
missing oracle dependencies produce a configuration warning.
