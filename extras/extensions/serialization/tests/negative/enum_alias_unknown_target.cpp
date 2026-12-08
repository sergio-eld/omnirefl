// Compilation must fail even with NDEBUG: the alias table names no enumerator.
// The writer must validate a shared policy just as the reader does.
#include <omnirefl/serialization/ryml.hpp>

enum class mode { idle, busy };

const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
  omni::fn::constant(std::make_tuple(std::make_pair(OMNI_META_STRING("missing"),
    std::make_tuple(OMNI_META_STRING("working"))))));

template <>
struct omni::ryml::cp::from_type_t<mode> {
  OMNI_CONSTRAINED_TEMPLATE((typename State),
    (omni::ryml::is_write_state<State>::value))
  auto operator()(State state, mode value) const -> ::ryml::NodeRef {
    return omni::ryml::reflected_scope::map_enum.tdm_policy(
      omni::fn::constant(policy))(std::move(state), value);
  }
};

int main() {
  return omni::ryml::as_json(mode::idle).empty() ? 1 : 0;
}
