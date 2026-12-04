#include "model.hpp"

#include <omnirefl/reflected_scope.hpp>

#include <cstddef>
#include <tuple>

struct field_count {
  template <typename Meta>
  std::size_t operator()(omni::record_meta_t<Meta> record) const {
    return std::tuple_size<decltype(record.accessible_data_members())>::value;
  }
};

int main() {
  return 2 == omni::reflected_call(field_count{}, omni::type_t<generated_model>{})
    ? 0 : 1;
}
