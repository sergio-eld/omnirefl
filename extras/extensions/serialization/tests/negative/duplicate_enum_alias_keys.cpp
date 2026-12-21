// Compilation must fail: a canonical name occurs twice in the same policy.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto aliases = std::make_tuple(
    std::make_pair(OMNI_META_STRING("busy"),
      std::make_tuple(OMNI_META_STRING("working"))),
    std::make_pair(OMNI_META_STRING("busy"),
      std::make_tuple(OMNI_META_STRING("running"))));
  const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
