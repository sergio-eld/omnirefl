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

// These names pass the candidate filter but have no tuple protocol. A missed
// probe must preserve the caller index for the next reflected root.
namespace first {
struct tuple {
  int value;
};
} // namespace first

namespace second {
struct tuple {
  int value;
};
} // namespace second

} // namespace

int main() {
  return outer(omni::type_t<first::tuple>{})
    + outer(omni::type_t<second::tuple>{});
}
