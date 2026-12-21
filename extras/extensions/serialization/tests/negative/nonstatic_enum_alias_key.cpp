// Compilation must fail: a literal pointer does not carry its text in its type.
// Use OMNI_META_STRING for the canonical name as well as its aliases.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto aliases = std::make_tuple(std::make_pair("busy",
    std::make_tuple(OMNI_META_STRING("working"))));
  const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
