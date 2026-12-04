/** Manual comparison with protoc-generated Google Protobuf C++ mappings.
 * Small/large records, nested collections, and packed fixed-width values.
 * Fixtures reuse the independent interoperability models and expected schema.
 * Build and run the protobuf_benchmark target; see the example README.
 */

#include "packet.pb.h"
#include "custom_packet.pb.h"
#include "packed.pb.h"
#include "policy_model.hpp"

#include <benchmark/benchmark.h>
#include <google/protobuf/io/coded_stream.h>
#include <google/protobuf/io/zero_copy_stream_impl_lite.h>
#include <iostream>
#include <numeric>
#include <string>

namespace {

struct packed_values {
  std::vector<double> values;
};

wire_models::packet packet(bool large) {
  auto result = wire_models::sample();
  if (large) {
    result.samples.resize(1024);
    std::iota(result.samples.begin(), result.samples.end(), 1);
    result.labels.assign(64, std::string(64, 'x'));
    result.scores.clear();
    for (unsigned index = 0; index != 64; ++index)
      result.scores.emplace("key_" + std::to_string(index), index + 1);
  }
  return result;
}

wire_models::custom_packet nested(bool large) {
  auto result = wire_models::custom_sample();
  if (large) {
    result.places.assign(256, {std::string(64, 'x'), 123});
    result.routes.clear();
    for (unsigned index = 0; index != 64; ++index)
      result.routes.emplace("key_" + std::to_string(index),
        wire_models::custom_location{std::string(64, 'y'), 456});
  }
  return result;
}

template <typename Google, typename Record, typename Selector>
bool add_case(const std::string &name, const Record &value, Selector selector) {
  const omni::protobuf::serialize_t write{.select_policy = selector};
  const omni::protobuf::deserialize_t read{.select_policy = selector};
  const auto encoded = write(value);
  if (!encoded) {
    std::cerr << encoded.error() << '\n';
    return false;
  }
  Google google;
  if (!google.ParseFromArray(encoded->data(),
        static_cast<int>(encoded->size()))) {
    std::cerr << "Google rejected fixture " << name << '\n';
    return false;
  }
  // Setup is outside timed loops. Both readers receive the identical Google
  // encoding, including map order. Writers return fresh owning results.
  std::string input;
  {
    google::protobuf::io::StringOutputStream sink(&input);
    google::protobuf::io::CodedOutputStream output(&sink);
    output.SetSerializationDeterministic(true);
    if (!google.SerializeToCodedStream(&output))
      return false;
  }
  if (!read(omni::type<Record>, input)) {
    std::cerr << "Omnirefl rejected fixture " << name << '\n';
    return false;
  }
  std::cout
    << name << ": google_bytes=" << input.size()
    << " omnirefl_bytes=" << encoded->size()
    << " google_capacity=" << google.SerializeAsString().capacity()
    << " omnirefl_capacity=" << encoded->capacity() << '\n';

  benchmark::RegisterBenchmark((name + "/serialize/google").c_str(),
    [google, size = input.size()](benchmark::State &state) {
      for (auto _ : state) {
        auto result = google.SerializeAsString();
        benchmark::DoNotOptimize(result);
      }
      state.SetBytesProcessed(state.iterations() * size);
    });
  benchmark::RegisterBenchmark((name + "/serialize/omnirefl").c_str(),
    [value, write, size = encoded->size()](benchmark::State &state) {
      for (auto _ : state) {
        auto result = write(value);
        benchmark::DoNotOptimize(result);
        if (!result) {
          state.SkipWithError(result.error().c_str());
          break;
        }
      }
      state.SetBytesProcessed(state.iterations() * size);
    });
  benchmark::RegisterBenchmark((name + "/deserialize/google").c_str(),
    [input](benchmark::State &state) {
      for (auto _ : state) {
        Google result;
        if (!result.ParseFromString(input)) {
          state.SkipWithError("Google parse failed");
          break;
        }
        benchmark::DoNotOptimize(result);
      }
      state.SetBytesProcessed(state.iterations() * input.size());
    });
  benchmark::RegisterBenchmark((name + "/deserialize/omnirefl").c_str(),
    [input, read](benchmark::State &state) {
      for (auto _ : state) {
        auto result = read(omni::type<Record>, input);
        benchmark::DoNotOptimize(result);
        if (!result) {
          state.SkipWithError(result.error().c_str());
          break;
        }
      }
      state.SetBytesProcessed(state.iterations() * input.size());
    });
  return true;
}

} // namespace

int main(int argc, char **argv) {
  benchmark::Initialize(&argc, argv);
  if (benchmark::ReportUnrecognizedArguments(argc, argv))
    return 1;
  packed_values packed{std::vector<double>(8192)};
  std::iota(packed.values.begin(), packed.values.end(), 0.0);
  if (!add_case<wire_models__packet>("packet/small",
        packet(false),
        omni::protobuf::select_policy)
    || !add_case<wire_models__packet>("packet/large",
      packet(true),
      omni::protobuf::select_policy)
    || !add_case<wire_models__custom_packet>("nested/small",
      nested(false),
      wire_models::custom_select_policy{})
    || !add_case<wire_models__custom_packet>("nested/large",
      nested(true),
      wire_models::custom_select_policy{})
    || !add_case<PackedValues>("packed/large",
      packed,
      omni::protobuf::select_policy))
    return 1;
  benchmark::RunSpecifiedBenchmarks();
  benchmark::Shutdown();
}
