#include "model.pb.h"
#include "google_oracle.hpp"

std::string google_encode_sample() {
  wire_models__packet message;
  message.set_id(-7);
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

bool google_accepts_sample(const std::string &bytes) {
  wire_models__packet message;
  if (!message.ParseFromString(bytes))
    return false;
  return -7 == message.id() && 9007199254740993ULL == message.total()
    && message.active() && 1.25f == message.ratio() && -2.5 == message.measurement()
    && "field sample" == message.title() && wire_models__status_ready == message.state()
    && "Oslo" == message.nested().city() && 4 == message.nested().count()
    && 3 == message.samples_size() && 1 == message.samples(0)
    && -2 == message.samples(1) && 300 == message.samples(2)
    && 2 == message.labels_size() && "first" == message.labels(0)
    && "second" == message.labels(1) && 2 == message.scores_size()
    && 7 == message.scores().at("alpha") && -1 == message.scores().at("beta");
}
