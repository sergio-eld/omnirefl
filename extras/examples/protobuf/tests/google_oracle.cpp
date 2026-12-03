#include "google_oracle.hpp"
#include "model.pb.h"

std::string google_encode_sample() {
  wire_models__packet message;
  message.set_id(-7);
  message.set_level(wire_models__severity_high);
  message.set_total(9007199254740993ULL);
  message.set_active(true);
  message.set_ratio(1.25f);
  message.set_measurement(-2.5);
  message.set_title("field sample");
  message.set_state(wire_models__status_ready);
  message.mutable_nested()->set_city("Oslo");
  message.mutable_nested()->set_count(4);
  message.add_samples(1);
  message.add_samples(-2);
  message.add_samples(300);
  message.add_labels("first");
  message.add_labels("second");
  (*message.mutable_scores())["alpha"] = 7;
  (*message.mutable_scores())["beta"] = -1;
  return message.SerializeAsString();
}

omni::compat::expected<wire_models::packet, std::string> google_decode(
  const std::string &bytes) {
  wire_models__packet message;
  if (!message.ParseFromString(bytes))
    return omni::compat::unexpected<std::string>{"Google rejected the message"};
  return wire_models::packet{
    message.id(),
    message.total(),
    message.active(),
    message.ratio(),
    message.measurement(),
    message.title(),
    static_cast<wire_models::status>(message.state()),
    {message.nested().city(), message.nested().count()},
    {message.samples().begin(), message.samples().end()},
    {message.labels().begin(), message.labels().end()},
    {message.scores().begin(), message.scores().end()},
    static_cast<wire_models::severity>(message.level()),
  };
}

std::string google_encode_custom() {
  wire_models__custom_packet message;
  message.set_id(7);
  message.mutable_nested()->set_city("x");
  message.mutable_nested()->set_count(4);
  auto *place = message.add_places();
  place->set_city("y");
  place->set_count(5);
  auto *route = &(*message.mutable_routes())["k"];
  route->set_city("z");
  route->set_count(6);
  message.mutable_fallback()->set_city("f");
  message.mutable_fallback()->set_count(7);
  return message.SerializeAsString();
}

omni::compat::expected<wire_models::custom_packet, std::string>
  google_decode_custom(const std::string &bytes) {
  wire_models__custom_packet message;
  if (!message.ParseFromString(bytes))
    return omni::compat::unexpected<std::string>{"Google rejected the message"};
  wire_models::custom_packet value{};
  value.id = message.id();
  value.nested = {message.nested().city(), message.nested().count()};
  for (const auto &place : message.places())
    value.places.push_back({place.city(), place.count()});
  for (const auto &route : message.routes())
    value.routes.emplace(route.first,
      wire_models::custom_location{route.second.city(), route.second.count()});
  if (message.has_fallback())
    value.fallback = wire_models::custom_location{message.fallback().city(),
      message.fallback().count()};
  return value;
}
