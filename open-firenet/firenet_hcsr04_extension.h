#pragma once

#include <array>
#include <cstdlib>
#include <cstring>
#include "firenet_extension.h"
#include "firenet_hcsr04.h"
#include "firenet_pin_registry.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

namespace firenet {

class Hcsr04Extension : public Extension {
 public:
  explicit Hcsr04Extension(PinRegistry& pins) : pins_(pins) {}
  ~Hcsr04Extension() override { stop(); }

  const char* id() const override { return "hcsr04"; }
  const char* name() const override { return "HC-SR04 Hopper Level"; }
  size_t configFieldCount() const override { return 5; }
  const ConfigField* configFields() const override {
    static const ConfigField fields[] = {
      {"trigger_pin", "TRIG GPIO", ConfigField::INT, "16", "", 0, 48},
      {"echo_pin", "ECHO GPIO", ConfigField::INT, "17", "", 0, 48},
      {"empty_dist_cm", "Distance when empty", ConfigField::INT, "100", "cm", 3, HCSR04_MAX_DISTANCE_CM},
      {"full_dist_cm", "Distance when full", ConfigField::INT, "2", "cm", HCSR04_MIN_DISTANCE_CM, HCSR04_MAX_DISTANCE_CM - 1},
      {"alert_percent", "Low level threshold", ConfigField::INT, "10", "%", 0, 100}
    };
    return fields;
  }

  bool validateConfig(const std::map<std::string, std::string>& settings, bool enabled,
                      std::string* error) const override {
    const Hcsr04Config cfg = readSettings(settings);
    if (!hcsr04ValidCalibration(cfg)) {
      if (error) *error = "Use 2 cm <= full distance < empty distance <= 400 cm";
      return false;
    }
    if (cfg.alertPercent < 0 || cfg.alertPercent > 100) {
      if (error) *error = "Low level threshold must be between 0 and 100%";
      return false;
    }
    if (!enabled) return true;
    if (cfg.triggerPin == cfg.echoPin) {
      if (error) *error = "TRIG and ECHO must use different GPIOs";
      return false;
    }
    for (int pin : {cfg.triggerPin, cfg.echoPin}) {
      const char* owner = pins_.getOwner(pin);
      if (owner && strcmp(owner, id()) == 0) continue;
      if (!pins_.isAvailable(pin, error)) return false;
    }
    return true;
  }

  bool begin(const std::map<std::string, std::string>& settings, I2CBus&, std::string* error) override {
    if (!validateConfig(settings, true, error)) return false;
    stop();
    cfg_ = readSettings(settings);
    if (!pins_.reserve(cfg_.triggerPin, id(), error)) return false;
    if (!pins_.reserve(cfg_.echoPin, id(), error)) {
      pins_.releaseByOwner(id());
      return false;
    }
    running_ = true;
    status_ = "waiting for measurement";
#ifdef ARDUINO
    done_ = xSemaphoreCreateBinary();
    if (!done_) {
      stop();
      if (error) *error = "Cannot allocate HC-SR04 task semaphore";
      return false;
    }
    pinMode(cfg_.triggerPin, OUTPUT);
    digitalWrite(cfg_.triggerPin, LOW);
    pinMode(cfg_.echoPin, INPUT);
    if (xTaskCreatePinnedToCore(taskEntry, "fn_hcsr04", 3072, this, 1, &task_, 0) != pdPASS) {
      task_ = nullptr;
      stop();
      if (error) *error = "Cannot start HC-SR04 measurement task";
      return false;
    }
#endif
    return true;
  }

  void stop() override {
    if (!running_) return;
#ifdef ARDUINO
    if (task_) {
      xTaskNotifyGive(task_);
      xSemaphoreTake(done_, portMAX_DELAY);
      task_ = nullptr;
    }
    if (done_) {
      vSemaphoreDelete(done_);
      done_ = nullptr;
    }
    pinMode(cfg_.triggerPin, INPUT);
    portENTER_CRITICAL(&readingMux_);
    pending_ = {};
    sampleReady_ = false;
    portEXIT_CRITICAL(&readingMux_);
#endif
    pins_.releaseByOwner(id());
    running_ = false;
    status_ = "stopped";
    for (auto& value : values_) value.valid = false;
  }

  void poll() override {
#ifdef ARDUINO
    Hcsr04Reading reading;
    portENTER_CRITICAL(&readingMux_);
    const bool ready = sampleReady_;
    if (ready) {
      reading = pending_;
      sampleReady_ = false;
    }
    portEXIT_CRITICAL(&readingMux_);
    if (!ready) return;
    values_[0].num_val = reading.distanceCm;
    values_[1].num_val = reading.fillPercent;
    values_[2].bool_val = reading.lowLevel;
    for (auto& value : values_) value.valid = reading.valid;
    status_ = reading.valid ? "ok" : "no valid echo";
#endif
  }

  bool isRunning() const override { return running_; }
  // A missed echo invalidates the readings. The GPIO task can recover at the next pulse.
  bool isHealthy() const override { return true; }
  const char* statusMessage() const override { return status_; }
  size_t valueCount() const override { return values_.size(); }
  const ExtensionValue* values() const override { return values_.data(); }

 private:
  static Hcsr04Config readSettings(const std::map<std::string, std::string>& settings) {
    const auto get = [&](const char* key, int fallback) {
      auto it = settings.find(key);
      if (it == settings.end()) return fallback;
      char* end = nullptr;
      const long value = std::strtol(it->second.c_str(), &end, 10);
      return (end != it->second.c_str() && *end == '\0' && value >= 0 && value <= HCSR04_MAX_DISTANCE_CM)
          ? static_cast<int>(value) : -1;
    };
    Hcsr04Config cfg;
    cfg.triggerPin = get("trigger_pin", cfg.triggerPin);
    cfg.echoPin = get("echo_pin", cfg.echoPin);
    cfg.emptyDistanceCm = get("empty_dist_cm", cfg.emptyDistanceCm);
    cfg.fullDistanceCm = get("full_dist_cm", cfg.fullDistanceCm);
    cfg.alertPercent = get("alert_percent", cfg.alertPercent);
    return cfg;
  }

  PinRegistry& pins_;
  Hcsr04Config cfg_;
  bool running_ = false;
  const char* status_ = "not started";
  std::array<ExtensionValue, 3> values_{{
    {"distance_cm", "Distance", ExtensionValue::DISTANCE, "cm", false, 0, false, false},
    {"fill_percent", "Fill", ExtensionValue::PERCENT, "%", false, 0, false, false},
    {"low_level", "Low pellet level", ExtensionValue::BINARY_ALERT, "", true, 0, false, false}
  }};

#ifdef ARDUINO
  static void taskEntry(void* arg) {
    auto* extension = static_cast<Hcsr04Extension*>(arg);
    extension->measure();
    xSemaphoreGive(extension->done_);
    vTaskDelete(nullptr);
  }

  void measure() {
    Hcsr04Filter filter;  // A new task starts with the current calibration and no history.
    do {
      digitalWrite(cfg_.triggerPin, LOW);
      delayMicroseconds(2);
      digitalWrite(cfg_.triggerPin, HIGH);
      delayMicroseconds(10);
      digitalWrite(cfg_.triggerPin, LOW);
      const Hcsr04Reading reading = filter.push(pulseIn(cfg_.echoPin, HIGH, 30000UL), cfg_);
      portENTER_CRITICAL(&readingMux_);
      pending_ = reading;
      sampleReady_ = true;
      portEXIT_CRITICAL(&readingMux_);
    } while (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000)) == 0);
  }

  TaskHandle_t task_ = nullptr;
  SemaphoreHandle_t done_ = nullptr;
  portMUX_TYPE readingMux_ = portMUX_INITIALIZER_UNLOCKED;
  Hcsr04Reading pending_;
  bool sampleReady_ = false;
#endif
};

} // namespace firenet
