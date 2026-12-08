// Compilation must fail even with NDEBUG: busy is absent from the policy
// keys, but is a canonical name once the actual enum is supplied.
#include <omnirefl/serialization/ryml.hpp>

enum class mode { idle, busy };

const auto policy = omni::mapping::enum_policy.tdm_aliases_by_name(
  omni::fn::constant(std::make_tuple(std::make_pair(OMNI_META_STRING("idle"),
    std::make_tuple(OMNI_META_STRING("busy"))))));

template <>
struct omni::ryml::cp::to_type_t<mode> {
  OMNI_CONSTRAINED_TEMPLATE((typename State),
    (omni::ryml::is_read_state<State>::value))
  auto operator()(State state, ::ryml::ConstNodeRef node,
    omni::type_t<mode> type) const -> omni::ryml::with_diagnostics_t<mode> {
    return omni::ryml::reflected_scope::map_node_to_enum.tdm_policy(
      omni::fn::constant(policy))(std::move(state), node, type);
  }
};

int main() {
  const auto result = omni::ryml::deserialize(omni::type_t<mode>{}, "busy");
  return result.value ? 0 : 1;
}
