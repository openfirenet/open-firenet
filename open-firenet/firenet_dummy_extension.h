#pragma once
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "firenet_extension.h"

namespace firenet {

// Minimal dummy extension for testing the extension base, config schema, generic outputs,
// MQTT discovery, and failsafe auto-disable without external hardware or libraries.
class DummyExtension : public Extension {
 public:
  DummyExtension() {
    values_ = {
      {"reading", "Reading", ExtensionValue::TEMPERATURE, "°C", false, 0.0f, false, false},
      {"alert", "Alert", ExtensionValue::BINARY_ALERT, "", true, 0.0f, false, false}
    };
  }

  const char* id() const override { return "dummy"; }
  const char* name() const override { return "Dummy Sensor"; }
  uint8_t i2cAddress() const override { return 0; }

  size_t configFieldCount() const override { return 2; }
  const ConfigField* configFields() const override {
    static const ConfigField fields[] = {
      {"offset", "Offset", ConfigField::FLOAT, "0.0", "°C", -50.0f, 50.0f},
      {"simulate_error", "Simulate error", ConfigField::BOOL, "false", "", 0.0f, 1.0f}
    };
    return fields;
  }

  bool begin(const std::map<std::string, std::string>& config, I2CBus& /*bus*/, std::string* /*error_msg*/) override {
    auto it_off = config.find("offset");
    offset_ = (it_off != config.end() && !it_off->second.empty()) ? std::strtof(it_off->second.c_str(), nullptr) : 0.0f;
    auto it_err = config.find("simulate_error");
    simulate_error_ = (it_err != config.end() && (it_err->second == "true" || it_err->second == "1"));

    running_ = true;
    healthy_ = true;
    status_ = "ok";
    updateValues();
    return true;
  }

  void stop() override {
    running_ = false;
    healthy_ = true;
    status_ = "stopped";
    for (auto& v : values_) v.valid = false;
  }

  void poll() override {
    if (!running_) return;
    if (simulate_error_) {
      healthy_ = false;
      status_ = "Simulated sensor failure";
      for (auto& v : values_) v.valid = false;
      return;
    }
    updateValues();
  }

  bool isRunning() const override { return running_; }
  bool isHealthy() const override { return healthy_; }
  const char* statusMessage() const override { return status_.c_str(); }

  size_t valueCount() const override { return values_.size(); }
  const ExtensionValue* values() const override { return values_.data(); }

 private:
  void updateValues() {
    float val = 21.5f + offset_;
    values_[0].num_val = val;
    values_[0].valid = true;
    values_[1].bool_val = (val > 30.0f);
    values_[1].valid = true;
  }

  std::vector<ExtensionValue> values_;
  float offset_ = 0.0f;
  bool simulate_error_ = false;
  bool running_ = false;
  bool healthy_ = true;
  std::string status_ = "not started";
};

} // namespace firenet
