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

The [sample application](main.cpp) prints the parsed command without opening
any files.

```console
$ ./build/cli_example input.txt extra.txt --jobs=3 --verbose
input.txt: 3 worker(s), 1 additional path(s)
verbose enabled
```

For a smaller example, `tool data.json --jobs=4` supplies the required input
positionally and overrides the worker count. The [executable guide](guide/main.cpp)
shows the complete parsing and help calls, including error handling.

```cpp
#include <omnirefl/cli.hpp>
#include <string>

struct arguments {
  std::string input;
  unsigned jobs = 1;
};

const char *argv[] = {"tool", "data.json", "--jobs=4"};
const auto result = omni::cli::deserialize(omni::type_t<arguments>{}, 3, argv);
// result->input == "data.json", result->jobs == 4
const auto help = omni::cli::render_help(omni::type_t<arguments>{});
```

Both operations return an owned result or an error string through
`omni::compat::expected`. Arguments follow C main's argc/argv convention
and are borrowed only during the call. To use the example as a dependency,
add both the copied directory and the installed Omnirefl prefix to
`CMAKE_PREFIX_PATH`. This example supplies its own source package.

```cmake
find_package(omnirefl_cli CONFIG REQUIRED)
target_link_libraries(app PRIVATE omni::cli)
omni_reflected_target(app)
```

## Customizing the command line

A **record policy** describes how arguments map to the members of one C++
record. For example, suppose you want help to show `--document` while older
scripts still pass `--input`. Set `name_overrides` to rename the `input` field
to `document`, then add `input` as an alias in `aliases_by_name`. Both
`tool --input=data.json` and `tool --document=data.json` now set the same
member. See `advanced.rename_option` in the guide for the complete policy.

Use `omni::cli::deserialize.fru_policy(policy)` and
`omni::cli::render_help.fru_policy(policy)` to apply the same policy to parsing
and help. Both tables use original C++ field names as keys. The C++20 guide
uses `omni::nttp_string<"input">` for a compile-time name. Before C++20, use
`OMNI_META_STRING("input")` for its value.
Explicit spellings are literal and omit the leading `--`. By default, long
names replace C++ underscores with hyphens. Only primary names appear in help
and generate short options from unique initial ASCII letters. The mapper
reserves `-h` and `--help`.

`filter_fields` selects which fields appear as options. For example,
`!omni::fn::field_name.equals(omni::nttp_string<"secret">{})` excludes the
`secret` member before positional order and short names are calculated.
Excluded fields retain their initialized state.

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
