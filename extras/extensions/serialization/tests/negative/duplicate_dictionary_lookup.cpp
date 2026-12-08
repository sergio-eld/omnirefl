// Compilation must fail: the free lookup requires unique keys, just like the
// owning wrapper. Otherwise summed match positions can select another value.
#include <omnirefl/extensions/dictionary.hpp>

struct settings { int host; };

const auto entries = std::make_tuple(
  std::make_pair(OMNI_META_STRING("host"), 1),
  std::make_pair(OMNI_META_STRING("host"), 2),
  std::make_pair(OMNI_META_STRING("port"), 3));

struct lookup_host {
  template <typename Meta>
  int operator()(omni::record_meta_t<Meta> record) const {
    return omni::lookup_dict(entries,
      std::get<0>(record.accessible_data_members()), 0);
  }
};

int main() {
  return omni::reflected_call(lookup_host{}, omni::type_t<settings>{});
}
