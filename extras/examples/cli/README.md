# Experimental command-line mapping

Read Unix-style arguments into flat C++ records. Reflection supplies option
names, field types, declaration comments, and assignment operations. C++11 and
later are supported. The executable guide uses C++20. The API is experimental
and may change.

Copy this directory and configure it with an installed Omnirefl package.
The application builds with C++11. CMake also enables the guide when its
C++20 requirements are met.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/omnirefl
cmake --build build
ctest --test-dir build --output-on-failure
```

Include `<omnirefl/cli.hpp>` in your application.

```cpp
const auto result = omni::cli::deserialize(omni::type<arguments>, argc, argv);
// Before C++14: omni::type_t<arguments>{}.
const auto help = omni::cli::render_help(omni::type<arguments>);
```

Both operations return `compat::expected<result, std::string>`, with owned
results and diagnostic strings. Arguments follow C main's argc/argv convention
and are borrowed only during the call. To use the example as a dependency,
add both the copied directory and the installed Omnirefl prefix to
`CMAKE_PREFIX_PATH`. This example supplies its own source package.

```cmake
find_package(omnirefl_cli CONFIG REQUIRED)
target_link_libraries(app PRIVATE omni::cli)
omni_reflected_target(app)
```

The [executable guide](guide/main.cpp) introduces mapping, flags, optional
values, diagnostics, help, and shared strategies. The standalone
[application example](main.cpp) handles a standalone --help request
successfully before mapping, including configuration errors from render_help.

Each operation binds a shared `mapping::record_policy_t` directly as
`.policy`, through `.tdm_policy` or C++20 designated initialization. Use the
same policy for parsing and help. Filtering controls option rows before
requiredness, positional order, and short-name uniqueness are calculated.
Filtered fields retain their initialized state.

By default, long names replace C++ underscores with hyphens. Use
`name_overrides` to replace a primary name and `aliases_by_name` to accept
additional long options. Both tables use original C++ field names as keys.
Use `OMNI_META_STRING` for keys, replacements and aliases. Spellings are literal
and omit the leading `--`. Only primary names appear in help and generate
short options from unique initial ASCII letters. The mapper reserves `-h` and `--help`.

The shared policy checks unknown fields and overlapping spellings. CLI also
checks collisions after underscore conversion and rejects empty names, leading
hyphens, equals signs, whitespace and embedded nulls.

`defaults_by_name` supplies values for omitted options before validation.
A producer can take field metadata or no arguments. Explicit arguments take
precedence, and invalid arguments fail conversion. Help checks which fields
have defaults without invoking producers.

Required scalars also accept positional arguments; a trailing vector collects
remaining positionals. Defaulted scalars, enums, optional values, vectors,
maps, and Boolean flags may be omitted. All spellings share the same assignment
state. Repeated vectors append; later scalars and duplicate map keys replace
prior values. Maps use --define KEY=VALUE. -- ends option recognition. Literal
long names are tried before synthesized --no- negation of Boolean flags.

Conversion and missing-required errors stop parsing without returning a partial
record. Shared field validators and record finalizers instead check completed
values, including omitted defaults, after successful parsing. They preserve
values and return `expected<T, Error>` with string-like errors or
`fn::expect::error`. Shared expectations such as `omni::fn::expect::non_negative`
report the failed constraint. Field validator errors identify primary options.
Conversion errors for long options use the supplied spelling. Finalizers report
record errors. Help checks the layout without running value validators.

The current mapper supports flat, default-constructible records whose selected
fields are writable and supported by built-in converters. Default initializer
discovery has the reflection core's existing limitations. Nested records,
subcommands, custom converters, and diagnostics-bearing validator results need
further contracts. A structured successful help-request result at arbitrary
argument positions is not implemented; the example handles standalone help.

[Tests](tests/main.cpp) preserve existing mapping and diagnostic behavior.
[Policy cases](tests/policy.cpp) exercise aliases, filtering, help,
assignment state, and final-value validation through the public C++11 API.
