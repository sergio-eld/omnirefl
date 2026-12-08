// Compilation must fail: distinct canonical names share an alias, even before
// either name is bound to an enum. Record membership cannot excuse overlap.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto aliases = std::make_tuple(
    std::make_pair(OMNI_META_STRING("idle"),
      std::make_tuple(OMNI_META_STRING("same"))),
    std::make_pair(OMNI_META_STRING("busy"),
      std::make_tuple(OMNI_META_STRING("same"))));
  const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
