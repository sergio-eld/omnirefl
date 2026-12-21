// Compilation must fail: alias text must be available during constant evaluation.
#include <omnirefl/extensions/mapping_policy.hpp>

int main() {
  const auto aliases = std::make_tuple(std::make_pair(OMNI_META_STRING("field"),
    std::make_tuple("legacy")));
  const auto policy = omni::mapping::record_policy.tdm_aliases_by_name(
    omni::fn::constant(aliases));
  static_cast<void>(policy);
}
