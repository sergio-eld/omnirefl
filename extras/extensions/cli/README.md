# Command-line mapping

Read Unix-style arguments into flat C++ records. Reflection supplies option
names, field types, declaration comments, and assignment operations. C++11 and
later are supported; examples use C++20.

```cpp
const auto result = omni::cli::deserialize(omni::type<arguments>, argc, argv);
// Before C++14: omni::type_t<arguments>{}.
const auto help = omni::cli::render_help(omni::type<arguments>);
```

Both operations return `compat::expected<result, std::string>`, with owned
results and diagnostic strings. Arguments follow C main's argc/argv convention
and are borrowed only during the call. The optional `cli` component provides
`omni::cli`:

```cmake
find_package(omnirefl CONFIG REQUIRED COMPONENTS cli)
target_link_libraries(app PRIVATE omni::cli)
omni_reflected_target(app)
```

The [executable guide](guide/main.cpp) introduces mapping, flags, optional
values, diagnostics, help, and shared strategies. The standalone
[application example](examples/main.cpp) handles a standalone --help request
successfully before mapping, including configuration errors from render_help.

Each operation binds a shared `mapping::record_strategy_t` directly as
`.strategy`, through `.tdm_strategy` or C++20 designated initialization. Use the
same strategy for parsing and help. Filtering controls option rows before
requiredness, positional order, and short-name uniqueness are calculated.
Filtered fields retain their initialized state.

Canonical long names replace C++ underscores with hyphens. Unique canonical
initial letters provide short options; -h/--help remain reserved. Shared alias
groups use original C++ field names as keys. Explicit aliases are literal long
spellings without leading --; they are not normalized and do not generate short
names, positional slots, or extra help rows. Help remains canonical-only.
Borrowed strategy names must outlive their configured operations.

Enumerable alias tables are checked for unknown fields, duplicate spellings,
canonical-name collisions, reserved help, and unusable option syntax: empty
names, leading hyphens, equals signs, whitespace, or embedded nulls. An opaque
`string_view -> optional<string_view>` alias resolver cannot enumerate its
accepted names; their validity and uniqueness remain the caller's responsibility.
Direct canonical long names and reserved help handling take precedence.

Required scalars also accept positional arguments; a trailing vector collects
remaining positionals. Defaulted scalars, enums, optional values, vectors,
maps, and Boolean flags may be omitted. All spellings share the same assignment
state. Repeated vectors append; later scalars and duplicate map keys replace
prior values. Maps use --define KEY=VALUE. -- ends option recognition. Literal
long names are tried before synthesized --no- negation of Boolean flags.

Conversion and missing-required errors stop parsing without returning a partial
record. Shared field validators and record finalizers instead check completed
values, including omitted defaults, after successful parsing. They preserve
values and return `expected<T, Error>` with string-like errors. Field errors
identify canonical options; finalizers report record errors. Help checks the
layout without running value validators.

The current mapper supports flat, default-constructible records whose selected
fields are writable and supported by built-in converters. Default initializer
discovery has the reflection core's existing limitations. Nested records,
subcommands, custom converters, and diagnostics-bearing validator results need
further contracts. A structured successful help-request result at arbitrary
argument positions is not implemented; the example handles standalone help.

[Tests](tests/main.cpp) preserve existing mapping and diagnostic behavior.
[Strategy cases](tests/strategy.cpp) exercise aliases, filtering, help,
assignment state, and final-value validation through the public C++11 API.
