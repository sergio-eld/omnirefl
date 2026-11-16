# Command-line mapping

CLI mapping reads conventional Unix-style arguments into flat C++ records.
Reflection supplies option names, field types, declaration comments, and
assignment operations. The parser uses an option table; it does not require
JSON's tree representation or mapping policies.

```cpp
auto result = omni::cli::deserialize(omni::type<arguments>, argc, argv);
// C++11: omni::type_t<arguments>{} replaces omni::type<arguments>.
```

The opt-in `cli` CMake component provides `omni::cli`. The
[executable guide](guide/main.cpp) introduces mapping, flags, optional values,
diagnostics, and help. The [application example](examples/main.cpp) handles a
standalone `--help` request successfully before mapping. Both projects are standalone CMake users
of the installed component.

Required scalars also accept positional arguments. A trailing vector collects
remaining positionals. Defaulted scalars, enums, optional values, vectors, maps,
and bool flags may be omitted. Repeated vectors collect values; later scalar
or map values replace earlier values. Maps use `--define key=value`. Unique
initial letters supply short aliases, and `--` ends option recognition.

The current interface supports flat, default-constructible records. Default
initializer discovery has Omnirefl's existing limitations. Nested records,
subcommands, and custom converters are not implemented yet.

[Tests](tests/main.cpp) cover valid inputs and diagnostics across supported
standards. Mapping reports one error without returning a partial record.
