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

`serialize` returns an owned `std::vector<std::uint8_t>`. Pass it directly to
`deserialize`, or pass a byte span, a string view or Google's serialized string.

The reader uses `std::span` when available. CMake fetches the header-only
[TCB Span](https://github.com/tcbrindle/span) fallback for older libraries.

Fields satisfying `omni::traits::byte_array_like` (`omni::traits::is_byte_array<T>`
before C++20) map to Protobuf `bytes`. These are contiguous ranges of
`std::uint8_t` or `std::byte` with `.data()` and `.size()`. Decode into a
vector or an exact-size `std::array`. A span can supply bytes for encoding.
Use `std::string` for text and `std::vector<std::uint32_t>` for repeated
unsigned integers.

The [executable guide](guide/main.cpp) starts with schema comparison and a
round trip through protoc-generated Google C++ classes, then introduces errors,
shared configuration, explicit field numbers, filtering, and nested validation.

```cmake
# Add this example directory to CMAKE_PREFIX_PATH.
find_package(omnirefl_protobuf CONFIG REQUIRED)
target_link_libraries(app PRIVATE omni::protobuf)
omni_reflected_target(app)
```

Copy this entire example directory. Its CMake project builds the C++20 guide
against an installed Omnirefl package; unsupported compilers warn and skip it.
Only the guide and tests need Google Protobuf and `protoc`, to demonstrate
interoperability with Google's implementation. CMake uses compatible installed
dependencies or builds the pinned 3.21.12 runtime and downloads matching host
`protoc`. If that executable cannot run on the host, CMake builds it from source;
that fallback requires a native compiler, including for cross builds.
The mapping implementation itself has no Google dependency:

```sh
cmake -S /path/to/protobuf -B build -DCMAKE_PREFIX_PATH=/path/to/omnirefl
cmake --build build
ctest --test-dir build
```

Each operation binds a `.select_policy` selector, configured through
`.fru_select_policy` or C++20 designated initialization. The selector accepts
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
`.record.name_overrides` changes field names in the rendered `.proto`. `render_proto`
checks each emitted name against `[A-Za-z_][A-Za-z0-9_]*` at compile time. If a
shared policy uses `packet-id`, replace it with `packet_id` in the Protobuf
selector via `.fru_name_overrides`. Field numbers and defaults use C++ names, so
renaming a field leaves its wire encoding unchanged. Record aliases do not
affect schema rendering.

For each enum, `render_proto` calls the same selector with `type<Enum>` and
expects a shared `mapping::enum_policy_t`. Delegate unhandled types to
`omni::protobuf::select_policy`. The renderer prefixes each primary name and
alias with the enum type name. For example, changing `busy` to `working` and
listing `busy` as an alias emits `status_working` followed by `status_busy`
with the same number. ProtoJSON writes the first name for each number.
Binary reads and writes use only the number. See `advanced.enum_names` in
the guide.

Unknown wire fields are skipped. The last singular scalar wins; repeated values
append; occurrences of a singular embedded message merge. Repeated message
fields append independent records. Duplicate map keys replace the previous
value. Numeric repetitions emit packed output and accept packed and unpacked
input. Missing fields use `.record.defaults_by_name` when configured, otherwise
`Record{}` defaults.
Explicit wire values, including zero, remain supplied. Defaults run after
merging and before validation; producers may be nullary or metadata-aware.
Scalar fields with configured defaults render as `optional` so Google writers
retain explicit zero, false, and empty-string values. Producers using older
implicit-presence schemas omit those values; they are indistinguishable from
missing fields and receive the configured default. Repeated/map fields have
no explicit presence: an empty collection from Google is likewise omitted.
Nonempty collection initializers currently participate in input merging:
`values{1, 2}` plus supplied `values{3}` becomes `{1, 2, 3}`. Presence-aware
default behavior remains undecided. Nonassignable fields keep their defaults
and are excluded from individual field validation. Embedded payload nesting
is bounded to 64 levels, counting messages and map entries below the root.
Scalar payloads and skipped unknown fields do not consume nesting levels.

Serialization sizes its initial buffer from schema minima, scalar/string
values, and constant-time range sizes, without visiting range elements.
Deserialization uses static wire widths and decoded packed lengths to reserve
element storage; it does not scan the input in advance.

Deserialization runs `.record.validate_fields` and `.record.finalize` after
all input has been decoded and merged. Checks see only surviving values,
including omitted defaults. Nested validation stops on the first error;
optionals are traversed only when engaged, while a field's own validator can
check absence. Validators preserve values and return `expected<T, Error>` with
a string-like error or `fn::expect::error`. Shared expectations produce an
owned constraint-failure message. Serialization does not run these validators.

Enums require a fixed underlying type (`enum class` or an explicit `: type`);
unknown wire values are preserved within that underlying type's range.

Groups, extensions, oneofs and zig-zag `sint` types are not implemented.
Collections inside other collections or optionals require
wrapper records. Deleted field numbers cannot yet be reserved. Custom byte
mappings need a corresponding schema contract. Custom defaults and runtime
validators are not translated into proto3 options; diagnostics-bearing
validators need a shared reporting contract. UTF-8 and narrow C++ integer range
checks remain incomplete.
Schema generation requires valid protobuf field identifiers without JSON-name
collisions and enum-value identifiers that do not collide with other
declarations.

[Tests](tests/policy.cpp) compare rendered declarations against checked-in
`.proto` files across supported C++ standards, including C++11. Those same
files feed protoc for the self-contained [round-trip tests](tests/round_trip.cpp):
Google reads Omnirefl's output, properties are compared, and Google's output
is read back. The same scenarios run in every supported C++ standard;
the guide remains C++20.

## Manual performance comparison

The opt-in C++20 `protobuf_benchmark` target compares this mapper with real
`protoc`-generated Google C++ code. It covers small and large mixed records,
nested-record collections, and a packed-double range, in both directions.
Setup also prints each writer's output-buffer capacity. Install Google
Benchmark >= 1.9; Google Protobuf uses the dependency selection described above.
Build the core package from the same revision as this example.
On Windows, use a Visual Studio developer shell with Ninja; include the Google
libraries' installation prefixes in `CMAKE_PREFIX_PATH`. On Linux/macOS,
installed Protobuf can also be discovered through `pkg-config`.

```sh
cmake -S extras/examples/protobuf -B build/protobuf-bench -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/omnirefl \
  -DOMNI_PROTOBUF_BUILD_BENCHMARKS=ON
cmake --build build/protobuf-bench --target protobuf_benchmark
python3 extras/examples/protobuf/benchmarks/report.py \
  build/protobuf-bench/benchmarks/results.json
```

The target runs nine interleaved repetitions and saves JSON. The report shows
median CPU time, Omnirefl's time as a percentage of Google's (100% means equal
time), and variation coefficients. Both readers receive identical deterministic
wire bytes; each timed operation constructs and destroys a fresh result.
Sources stay warm between iterations. Benchmarks remain disabled in ordinary
builds and CI; no timings are registered as tests.

Build `protobuf_compare` to run the executable with your own Google Benchmark
flags. To compare Omnirefl revisions, configure a separate build directory with
`-DOMNI_PROTOBUF_BENCHMARK_SOURCE=/path/to/other/extras/examples/protobuf`.
It selects that implementation's headers while retaining the same fixtures,
Google oracle, core package and dependencies. Use compatible example interfaces
and identical build flags for both builds.

## Compilation scaling

The independent [compile-cost project](benchmarks/compile_cost/CMakeLists.txt)
measures wide and deeply nested records, separating reads, writes, and schema
rendering. It uses the generic timing/peak-memory driver described in
[Performance tracking](../../../docs/performance-tracking.md#protobuf-compilation-scaling).
It is opt-in and is not built by ordinary example builds or CI.
