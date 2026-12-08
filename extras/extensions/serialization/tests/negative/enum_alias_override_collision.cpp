// Compilation must fail: an alias duplicates the overridden primary name.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto overrides = omni::mapping::names_dict(
    std::make_pair(OMNI_META_STRING("busy"), OMNI_META_STRING("running")));
  const auto aliases = std::make_tuple(std::make_pair(OMNI_META_STRING("busy"),
    std::make_tuple(OMNI_META_STRING("running"))));
  const auto policy = omni::mapping::enum_policy
    .tdm_name_overrides(omni::fn::constant(overrides))
    .tdm_aliases_by_name(omni::fn::constant(aliases));
  static_cast<void>(policy);
}
