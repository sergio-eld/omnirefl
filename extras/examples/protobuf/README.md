# Experimental Protobuf example

This example has no stable API commitment. It may be promoted to a supported
extension once its design matures. Its headers and CMake configuration ship
with the examples, outside the installed Omnirefl components.

Serialize reflected C++ records, deserialize Protobuf wire bytes, and generate
matching proto3 declarations without a Google runtime dependency. C++11 and
later are supported; examples below use C++20.

```cpp
const auto bytes = omni::protobuf::serialize(value);
if (bytes) {
  const auto result = omni::protobuf::deserialize(omni::type<packet>, *bytes);
  // Before C++14: omni::type_t<packet>{}.
}
const auto schema = omni::protobuf::render_proto(omni::type<packet>);
```

All three operations return `compat::expected<result, std::string>`. Results
and errors own their storage; input bytes are borrowed only during the call.
The [executable guide](guide/main.cpp) introduces defaults, errors, shared
configuration, explicit field numbers, filtering, and nested validation.

```cmake
# Add this example directory to CMAKE_PREFIX_PATH.
find_package(omnirefl_protobuf CONFIG REQUIRED)
target_link_libraries(app PRIVATE omni::protobuf)
omni_reflected_target(app)
```

Copy this entire example directory. Its own CMake project builds the executable
guide against an installed Omnirefl package:

```sh
cmake -S /path/to/protobuf -B build -DCMAKE_PREFIX_PATH=/path/to/omnirefl
cmake --build build
ctest --test-dir build
```

Each operation binds a `.select_policy` selector, configured through
`.tdm_select_policy` or C++20 designated initialization. The selector accepts
`type<Record>` and returns that record's `message_policy_t`. Reuse it across
all three operations so their layouts agree:

```cpp
const omni::protobuf::serialize_t serialize{.select_policy = select_policy};
const omni::protobuf::deserialize_t deserialize{.select_policy = select_policy};
const omni::protobuf::render_proto_t render_proto{
  .select_policy = select_policy};
```

The default selector uses `cp::field_numbers<Record>`. Register a tuple of
canonical C++ field-name/number pairs once to share it across all three
operations. C++11 uses a `cp::field_numbers_t<Record>` nullary callable instead.
`field_numbers_dict` builds either table. Without a registration, numbering
follows accessible non-static data-member order, starting at one.

`message_policy_t` contains `.record`, the shared
`mapping::record_policy_t`, and `.field_numbers`, a tuple of canonical C++
field-name/number pairs. Defaults number accessible non-static data members
starting at one. Filtering leaves gaps; explicit overrides are checked against
all original fields, including retained default numbers and filtered fields.
Reordering or deleting declarations still changes implicit numbering. Use
explicit IDs for published schemas. Static members and functions are excluded.
Aliases do not change binary numbering or canonical `.proto` names.

Unknown wire fields are skipped. The last singular scalar wins; repeated values
append; occurrences of a singular embedded message merge. Repeated message
fields append independent records. Duplicate map keys replace the previous
value. Numeric repetitions accept packed and unpacked input. Missing fields
retain `Record{}` defaults; shared `.defaults_by_name` is not yet applied. Nonassignable fields keep those defaults during
deserialization and are excluded from individual field validation. Embedded
payload nesting is bounded to 64 levels.

Deserialization runs `.record.validate_fields` and `.record.finalize` after
all input has been decoded and merged. Checks see only surviving values,
including omitted defaults. Nested validation stops on the first error;
optionals are traversed only when engaged, while a field's own validator can
check absence. Validators preserve values and return `expected<T, Error>` with
a string-like error. Serialization does not run these validators.

Groups, extensions, oneofs, zig-zag `sint` types, and a distinct `bytes` mapping
are not implemented. Collections inside other collections or optionals require
wrapper records. Deleted field numbers cannot yet be reserved. Custom byte
mappings need a corresponding schema contract. Runtime validators are not
translated into proto3 options; diagnostics-bearing validators need a shared
reporting contract. UTF-8 and narrow C++ integer range checks remain incomplete.
Schema generation requires valid protobuf field identifiers without JSON-name
collisions and enum-value identifiers that do not collide with other declarations.

[Tests](tests/policy.cpp) check known bytes, matching declarations, and
configured layouts. When native `protoc` and a pkg-config-discoverable Google
protobuf development package are available, the test build compiles both
default and configured schemas with `protoc` and checks interoperability in
both directions. Only the oracle links Google protobuf; its C++17 requirement
does not change the mapper's C++11 baseline. Missing oracle dependencies produce
a configuration warning.
