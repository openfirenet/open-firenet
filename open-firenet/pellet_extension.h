#pragma once
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include "firenet_extension.h"
#include "pellet_calc.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <Wire.h>
#include <VL53L0X.h>
#endif

namespace firenet {

class PelletExtension : public Extension {
 public:
  PelletExtension() {
    initValues(values_);
    initValues(pending_values_);
  }

  ~PelletExtension() override {
    stop();
  }

  const char* id() const override { return "pellet_level"; }
  const char* name() const override { return "Pellet Level Sensor"; }
  uint8_t i2cAddress() const override { return 0x29; }

  size_t configFieldCount() const override { return 4; }

  const ConfigField* configFields() const override {
    static const ConfigField fields[] = {
      {"tank_height_cm", "Tank height", ConfigField::FLOAT, "65.0", "cm", 10.0f, 200.0f},
      {"min_distance_cm", "Min distance / sensor offset", ConfigField::FLOAT, "10.3", "cm", 1.0f, 50.0f},
      {"capacity_kg", "Tank capacity", ConfigField::FLOAT, "40.0", "kg", 5.0f, 200.0f},
      {"low_threshold_percent", "Low pellet alert threshold", ConfigField::FLOAT, "20.0", "%", 0.0f, 100.0f}
    };
    return fields;
  }

  bool begin(const std::map<std::string, std::string>& config, I2CBus& bus, std::string* error_msg) override {
    stop();

    bus_ = &bus;
    parseConfig(config);

    if (!bus_->isReady()) {
      if (error_msg) *error_msg = "I2C bus not ready";
      running_ = false;
      healthy_ = false;
      status_ = "I2C bus not ready";
      return false;
    }

    if (!bus_->probe(i2cAddress())) {
      if (error_msg) *error_msg = "VL53L0X not found at I2C address 0x29";
      running_ = false;
      healthy_ = false;
      status_ = "Sensor not found (0x29)";
      return false;
    }

#ifdef ARDUINO
    {
      std::lock_guard<std::mutex> lk(bus_->mutex());
      sensor_.setBus(&Wire);
      sensor_.setTimeout(100);
      if (!sensor_.init()) {
        if (error_msg) *error_msg = "VL53L0X init() failed";
        running_ = false;
        healthy_ = false;
        status_ = "Sensor init failed";
        return false;
      }
      sensor_.setMeasurementTimingBudget(50000); // 50 ms
    }
#endif

    filter_.clear();
    error_count_ = 0;
    {
      std::lock_guard<std::mutex> lk(state_mx_);
      pending_healthy_ = true;
      pending_status_ = "ok";
      initValues(pending_values_);
    }

    running_ = true;
    healthy_ = true;
    status_ = "ok";

#ifdef ARDUINO
    stop_req_ = false;
    xTaskCreatePinnedToCore(&PelletExtension::taskEntry, "fn_pellet", 4096, this, 1, &task_, 0);
#else
    measureOnce();
    poll();
#endif
    return true;
  }

  void stop() override {
#ifdef ARDUINO
    if (task_) {
      stop_req_ = true;
      xTaskNotifyGive(task_);
      uint32_t t0 = millis();
      while (task_ && (millis() - t0 < 500)) {
        delay(5);
      }
      task_ = nullptr;
    }
#endif
    running_ = false;
    healthy_ = true;
    status_ = "stopped";
    filter_.clear();
    for (auto& v : values_) {
      v.valid = false;
    }
  }

  // Called from loop(): never touches I2C, only syncs snapshots produced by the measurement task.
  void poll() override {
    if (!running_) return;
    std::lock_guard<std::mutex> lk(state_mx_);
    values_ = pending_values_;
    healthy_ = pending_healthy_;
    status_ = pending_status_;
  }

  bool isRunning() const override { return running_; }
  bool isHealthy() const override { return healthy_; }
  const char* statusMessage() const override { return status_.c_str(); }

  size_t valueCount() const override { return values_.size(); }
  const ExtensionValue* values() const override { return values_.data(); }

 private:
  static void initValues(std::vector<ExtensionValue>& vec) {
    vec = {
      {"distance_cm", "Distance", ExtensionValue::DISTANCE, "cm", false, 0.0f, false, false},
      {"level_percent", "Level", ExtensionValue::PERCENT, "%", false, 0.0f, false, false},
      {"remaining_kg", "Remaining", ExtensionValue::MASS, "kg", false, 0.0f, false, false},
      {"low", "Low Alert", ExtensionValue::BINARY_ALERT, "", true, 0.0f, false, false}
    };
  }

  void parseConfig(const std::map<std::string, std::string>& config) {
    auto get_f = [&](const char* key, float def) -> float {
      auto it = config.find(key);
      if (it != config.end() && !it->second.empty()) {
        return std::strtof(it->second.c_str(), nullptr);
      }
      return def;
    };
    cfg_.enabled = true;
    cfg_.tank_height_cm = get_f("tank_height_cm", 65.0f);
    cfg_.min_distance_cm = get_f("min_distance_cm", 10.3f);
    cfg_.capacity_kg = get_f("capacity_kg", 40.0f);
    cfg_.low_threshold_percent = get_f("low_threshold_percent", 20.0f);
  }

#ifdef ARDUINO
  static void taskEntry(void* arg) {
    auto* self = static_cast<PelletExtension*>(arg);
    self->taskLoop();
    self->task_ = nullptr;
    vTaskDelete(nullptr);
  }

  void taskLoop() {
    while (!stop_req_) {
      measureOnce();
      if (stop_req_) break;
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(10000));
    }
  }
#endif

  void measureOnce() {
#ifdef ARDUINO
    if (!bus_ || !bus_->isReady()) {
      handleError("I2C bus not ready");
      return;
    }

    uint16_t dist_mm = 0;
    bool timeout = false;
    {
      std::lock_guard<std::mutex> lk(bus_->mutex());
      dist_mm = sensor_.readRangeSingleMillimeters();
      timeout = sensor_.timeoutOccurred();
    }

    bool invalid = timeout || dist_mm >= 8190 || dist_mm == 65535 || dist_mm > 2000;
    if (invalid) {
      handleError("Read timeout or out of range");
      return;
    }

    error_count_ = 0;
    filter_.recordSuccess(dist_mm / 10.0f);
    pellet::PelletResult res = pellet::calculatePelletLevel(filter_.averageDistance(), cfg_);
    std::lock_guard<std::mutex> lk(state_mx_);
    pending_healthy_ = true;
    pending_status_ = "ok";
    applyResult(pending_values_, res);
#else
    pellet::PelletResult res = pellet::calculatePelletLevel(35.0f, cfg_);
    std::lock_guard<std::mutex> lk(state_mx_);
    pending_healthy_ = true;
    pending_status_ = "ok";
    applyResult(pending_values_, res);
#endif
  }

  void handleError(const char* reason) {
    error_count_++;
    std::lock_guard<std::mutex> lk(state_mx_);
    if (error_count_ >= 5) {
      pending_healthy_ = false;
      pending_status_ = std::string("Failsafe: ") + reason;
      for (auto& v : pending_values_) v.valid = false;
    } else {
      pending_status_ = reason;
    }
  }

  static void applyResult(std::vector<ExtensionValue>& vec, const pellet::PelletResult& res) {
    vec[0].num_val = res.distance_cm;
    vec[0].valid = res.valid;
    vec[1].num_val = res.level_percent;
    vec[1].valid = res.valid;
    vec[2].num_val = res.remaining_kg;
    vec[2].valid = res.valid;
    vec[3].bool_val = res.low;
    vec[3].valid = res.valid;
  }

  I2CBus* bus_ = nullptr;
  pellet::PelletConfig cfg_;
  pellet::PelletFilter filter_;

  std::vector<ExtensionValue> values_;
  std::vector<ExtensionValue> pending_values_;
  mutable std::mutex state_mx_;

  bool running_ = false;
  bool healthy_ = true;
  bool pending_healthy_ = true;
  std::string status_ = "not started";
  std::string pending_status_ = "not started";
  int error_count_ = 0;

#ifdef ARDUINO
  VL53L0X sensor_;
  TaskHandle_t task_ = nullptr;
  volatile bool stop_req_ = false;
#endif
};

} // namespace firenet
