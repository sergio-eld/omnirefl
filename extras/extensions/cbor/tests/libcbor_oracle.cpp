#include "libcbor_oracle.hpp"
#include <cbor.h>
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace {

// libcbor increments inserted references; release the temporary ownership here.
void add(cbor_item_t *map, const char *name, cbor_item_t *value) {
  auto *key = cbor_build_string(name);
  if (!map || !key || !value || !cbor_map_add(map, {key, value}))
    std::abort();
  cbor_decref(&key);
  cbor_decref(&value);
}

void append(cbor_item_t *array, cbor_item_t *value) {
  if (!array || !value || !cbor_array_push(array, value))
    std::abort();
  cbor_decref(&value);
}

// Test-only diagnostic notation compares values independently of integer/float
// encoding width and map order. The fixture contains simple ASCII strings.
std::string notation(const cbor_item_t *item) {
  if (cbor_isa_uint(item))
    return std::to_string(cbor_get_int(item));
  if (cbor_isa_negint(item))
    return "-" + std::to_string(cbor_get_int(item) + 1);
  if (cbor_isa_string(item))
    return "\"" + std::string(reinterpret_cast<const char *>(
      cbor_string_handle(item)), cbor_string_length(item)) + "\"";
  if (cbor_is_bool(item))
    return cbor_get_bool(item) ? "true" : "false";
  if (cbor_is_float(item))
    return std::to_string(cbor_float_get_float(item));
  if (cbor_isa_array(item)) {
    std::string result = "[";
    for (std::size_t index = 0; index < cbor_array_size(item); ++index) {
      if (index)
        result += ',';
      result += notation(cbor_array_handle(item)[index]);
    }
    return result + ']';
  }
  if (cbor_isa_map(item)) {
    std::vector<std::string> pairs;
    for (std::size_t index = 0; index < cbor_map_size(item); ++index) {
      const auto &pair = cbor_map_handle(item)[index];
      pairs.push_back(notation(pair.key) + ':' + notation(pair.value));
    }
    std::sort(pairs.begin(), pairs.end());
    std::string result = "{";
    for (std::size_t index = 0; index < pairs.size(); ++index)
      result += (index ? "," : "") + pairs[index];
    return result + '}';
  }
  return "<unsupported fixture item>";
}

} // namespace

std::string libcbor_encode_sample() {
  auto *root = cbor_new_definite_map(8);
  auto *counts = cbor_new_definite_map(2);
  add(counts, "y", cbor_build_negint8(2)); // -1 - 2 = -3.
  add(counts, "x", cbor_build_uint8(2));
  add(root, "counts", counts);
  auto *samples = cbor_new_definite_array(3);
  append(samples, cbor_build_uint8(1));
  append(samples, cbor_build_negint8(1));
  append(samples, cbor_build_uint16(300));
  add(root, "samples", samples);
  auto *position = cbor_new_definite_map(2);
  add(position, "column", cbor_build_negint8(1));
  add(position, "row", cbor_build_uint8(4));
  add(root, "origin", position);
  add(root, "state", cbor_build_uint8(3));
  add(root, "reading", cbor_build_float4(1.5f));
  add(root, "active", cbor_build_bool(true));
  add(root, "label", cbor_build_string("CBOR sample"));
  add(root, "id", cbor_build_negint8(6));
  unsigned char *buffer = nullptr;
  std::size_t capacity = 0;
  const auto size = cbor_serialize_alloc(root, &buffer, &capacity);
  const std::string result(reinterpret_cast<const char *>(buffer), size);
  std::free(buffer);
  cbor_decref(&root);
  return result;
}

bool libcbor_accepts_sample(const std::string &bytes) {
  cbor_load_result loaded{};
  auto *root = cbor_load(reinterpret_cast<const unsigned char *>(bytes.data()),
    bytes.size(), &loaded);
  if (!root)
    return false;
  const bool valid = loaded.read == bytes.size() && notation(root)
    == R"({"active":true,"counts":{"x":2,"y":-3},"id":-7,"label":"CBOR sample","origin":{"column":-2,"row":4},"reading":1.500000,"samples":[1,-2,300],"state":3})";
  cbor_decref(&root);
  return valid;
}
