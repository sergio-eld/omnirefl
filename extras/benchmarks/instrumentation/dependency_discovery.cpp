// Manual reproducer for caller-index reuse across separate reflected roots.
// Build benchmark.dependency_discovery.omni.force to see instrumentation
// timings.
#include <omnirefl/functional.hpp>
#include <omnirefl/reflected_scope.hpp>

namespace {

// Both wrappers precede the records so completeness checks must follow callers
// through two instantiation sites to reach main.

template <typename T>
int inner(omni::type_t<T> type) {
  return omni::reflected_call(omni::fn::constant(0), type);
}

template <typename T>
int outer(omni::type_t<T> type) {
  return inner(type);
}

struct first_record {
  int value;
};
struct second_record {
  int value;
};

} // namespace

int main() {
  return outer(omni::type_t<first_record>{})
    + outer(omni::type_t<second_record>{});
}
