# CLI mapping proof of concept

The [example](examples/main.cpp) maps a plain record into Unix-style arguments.
Field comments become help descriptions. Parsing uses a runtime option table;
reflection supplies its names, types, and assignment operations.

```cpp
auto result = omni::cli::parse_cli<arguments>(argc, argv);
```

Use the `cli` CMake component and link `omni::cli`. The example handles
`--help` with `render_help<arguments>()` before parsing, so help exits successfully.

Required scalars also accept positional arguments. A trailing vector collects
remaining positionals. Defaulted scalars, enums, optional values, vectors, maps,
and bool flags may be omitted. Vectors append; repeated scalar/map values keep
the last value. Maps use `--define key=value`. Unique first letters are short
aliases. `--` stops option parsing.

This initial implementation supports flat, default-constructible records.
Initializer discovery has Omnirefl's existing limitations; an unrecognized
scalar initializer cannot make its option optional. Enum options always retain
the initialized value when omitted. Nested records, subcommands, and custom
converters are not implemented yet.

[Tests](tests/test.cpp) cover both accepted arguments and error paths in C++11
and C++23, with exceptions disabled.
