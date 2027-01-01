#pragma once
#include <cmath>
#include <cstdint>
#include <deque>

namespace firenet {
namespace pellet {

struct PelletConfig {
  float tank_height_cm = 65.0f;
  float min_distance_cm = 10.3f;
  float capacity_kg = 40.0f;
  float low_threshold_percent = 20.0f;

  bool isValid() const {
    if (!std::isfinite(tank_height_cm) || !std::isfinite(min_distance_cm) ||
        !std::isfinite(capacity_kg) || !std::isfinite(low_threshold_percent)) {
      return false;
    }
    if (tank_height_cm <= 0.0f) return false;
    if (min_distance_cm < 0.0f || min_distance_cm >= tank_height_cm) return false;
    if (capacity_kg <= 0.0f) return false;
    if (low_threshold_percent < 0.0f || low_threshold_percent > 100.0f) return false;
    return true;
  }
};

struct PelletResult {
  bool available = false;
  bool valid = false;
  float distance_cm = 0.0f;
  float level_percent = 0.0f;
  float remaining_kg = 0.0f;
  bool low = false;
};

// Validate a raw VL53L0X reading in millimeters (rejects timeouts, 0 mm glitches,
// values above the 200 cm max tank height, and out-of-range markers 8190/65535).
inline bool isValidDistanceMm(uint16_t dist_mm, bool timeout) {
  return !timeout && dist_mm > 0 && dist_mm <= 2000;
}

// Pure calculation function without hardware dependencies.
inline PelletResult calculatePelletLevel(float distance_cm, const PelletConfig& cfg) {
  PelletResult res;
  res.available = true;
  res.valid = true;
  res.distance_cm = distance_cm;

  const float fill_height_cm = cfg.tank_height_cm - distance_cm;
  const float span = cfg.tank_height_cm - cfg.min_distance_cm;
  float pct = 0.0f;
  if (span > 0.0001f) {
    pct = (fill_height_cm / span) * 100.0f;
  }
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;

  res.level_percent = pct;
  res.remaining_kg = (pct / 100.0f) * cfg.capacity_kg;
  res.low = pct < cfg.low_threshold_percent;
  return res;
}

// Moving average filter over the last 5 valid measurements.
class PelletFilter {
 public:
  static constexpr size_t WINDOW_SIZE = 5;

  void recordSuccess(float distance_cm) {
    if (history_.size() >= WINDOW_SIZE) {
      history_.pop_front();
    }
    history_.push_back(distance_cm);
  }

  bool hasValue() const {
    return !history_.empty();
  }

  float averageDistance() const {
    if (history_.empty()) return 0.0f;
    float sum = 0.0f;
    for (float v : history_) sum += v;
    return sum / static_cast<float>(history_.size());
  }

  void clear() {
    history_.clear();
  }

  size_t count() const {
    return history_.size();
  }

 private:
  std::deque<float> history_;
};

}  // namespace pellet
}  // namespace firenet
