#pragma once

/** Static dictionary-key checks and metadata-based tuple lookup.
 * Key checks do not require instrumentation; lookup requires reflected scope.
 */
#include <omnirefl/extensions/impl/dictionary.hpp>
#include <omnirefl/extensions/traits.hpp>

#include <tuple>

namespace omni {

/** Check uniqueness of a tuple of static strings or keys of pair-like entries.
 * Mapped values are not inspected. */
template <typename... Entry>
struct unique_keys<std::tuple<Entry...>> {
  static_assert(
    compat::conjunction<
      traits::is_static_string<detail::dictionary::key_type<Entry>>...>::value,
    "Dictionary keys must be static-string tokens");
  static constexpr bool value = detail::dictionary::unique_keys(
    detail::dictionary::key_names<sizeof...(Entry)>{
      {detail::dictionary::key_type<Entry>::view()...}});
};

} // namespace omni

// Metadata lookup uses the real wrapper definitions; policy-only key checks
// remain available without pulling in reflected_scope.hpp.
#if defined(OMNI_TOOL_RUN) \
  || defined(OMNI_INCLUDED_GENERATED_REFLECTION_HEADER)
#  include <omnirefl/reflected_scope.hpp>

namespace omni {

// REFACTORME: [high] Rename lookup_dict to describe the lookup by field name.
/** Select a unique static-key pair's mapped value by field metadata or binding.
 * Missing entries return `fallback`; the tuple and fallback must outlive use
 * of the returned reference. */
OMNI_CONSTRAINED_TEMPLATE(
  (typename Field, typename DefaultValue, typename... Pairs),
  ((traits::is<data_member_meta_t, Field>()
     || traits::is<data_member_binding_t, Field>())
    && compat::conjunction<
      traits::is_pair_like<compat::remove_cvref_t<Pairs>>...>::value))
constexpr auto lookup_dict(const std::tuple<Pairs...> &entries, Field,
  const DefaultValue &fallback)
  -> typename detail::dictionary::selected_value_for<
    Field, DefaultValue, Pairs...>::type {
  static_assert(unique_keys<std::tuple<Pairs...>>::value,
    "Dictionary keys must be unique");
  return detail::dictionary::selected_value_for<
    Field, DefaultValue, Pairs...>::read(entries, fallback);
}

} // namespace omni
#endif
