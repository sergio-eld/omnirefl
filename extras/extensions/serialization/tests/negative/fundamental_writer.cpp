#include <omnirefl/serialization/ryml.hpp>

// Exercise both registration forms across the supported language modes.
#if defined(__cpp_variable_templates) && 201304L <= __cpp_variable_templates
template <>
constexpr auto omni::ryml::cp::from_type<int> = omni::ryml::map_integral;
#else
template <>
struct omni::ryml::cp::from_type_t<int> {};
#endif

int main() {
  (void)omni::ryml::reflected_scope::mapping_from_type(
    omni::type_t<const int &>{});
}
