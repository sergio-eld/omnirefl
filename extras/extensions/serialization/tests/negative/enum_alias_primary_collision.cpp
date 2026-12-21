// Compilation must fail: an alias duplicates another entry's primary name.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto aliases = std::make_tuple(
    std::make_pair(OMNI_META_STRING("idle"),
      std::make_tuple(OMNI_META_STRING("busy"))),
    std::make_pair(OMNI_META_STRING("busy"), std::tuple<>{}));
  const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
