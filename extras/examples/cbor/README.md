# Experimental CBOR example

Encode reflected C++11 records as CBOR maps and decode them without a
third-party CBOR runtime. Field names become map keys by default.

```cpp
struct message {
  std::string text;
  std::vector<std::uint8_t> data;
};

const message source{"Hi", {0x48, 0x69}};
const auto bytes = omni::cbor::serialize(source);
if (bytes) {
  const auto decoded = omni::cbor::deserialize(omni::type_t<message>{}, *bytes);
}
```

The [C++11 example](examples/main.cpp) shows how the same bytes encode as
text and binary data. The [C++20 guide](guide/main.cpp) checks interoperability
with nlohmann JSON and covers maps, optional fields, key overrides, aliases,
validation and separate CDDL schemas for reading and writing.

The reader rejects unknown keys by default and limits nesting to 64 levels.
Only definite-length items are supported. Mapped fields cannot carry CBOR tags.

## Run the example and guide

From this directory, with Omnirefl installed, run

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/omnirefl
cmake --build build
ctest --test-dir build --output-on-failure
```

CMake builds the guide when the compiler supports its C++20 features.
Install the Ruby [cddl tool](https://rubygems.org/gems/cddl) before configuring
a native build to check the schemas independently.

## Use in your project

Add this directory and the Omnirefl installation to `CMAKE_PREFIX_PATH`.
The example provides its own CMake package.

```cmake
find_package(omnirefl_cbor CONFIG REQUIRED)
target_link_libraries(app PRIVATE omni::cbor)
omni_reflected_target(app)
```
