#pragma once

#include <math.h>
#include <stdio.h>

namespace firenet {

constexpr int HCSR04_MIN_DISTANCE_CM = 2;
constexpr int HCSR04_MAX_DISTANCE_CM = 400;

struct Hcsr04Config {
  bool enabled = false;
  int triggerPin = 16, echoPin = 17;
  int minHeightCm = 0, maxHeightCm = 100, alertHeightCm = 10;
  int fullDistanceCm = HCSR04_MIN_DISTANCE_CM;
};

inline bool hcsr04ValidCalibration(const Hcsr04Config& cfg) {
  return cfg.minHeightCm >= 0 && cfg.minHeightCm < cfg.maxHeightCm &&
         cfg.maxHeightCm <= HCSR04_MAX_DISTANCE_CM &&
         cfg.fullDistanceCm >= HCSR04_MIN_DISTANCE_CM && cfg.fullDistanceCm < cfg.maxHeightCm &&
         cfg.alertHeightCm >= cfg.minHeightCm && cfg.alertHeightCm <= cfg.maxHeightCm;
}

inline int hcsr04FillPercent(float distanceCm, int fullDistanceCm, int emptyDistanceCm) {
  const float percent = (emptyDistanceCm - distanceCm) * 100.0f /
                        (emptyDistanceCm - fullDistanceCm);
  if (percent <= 0.0f) return 0;
  if (percent >= 100.0f) return 100;
  return (int)lroundf(percent);
}

inline bool hcsr04ParseConfig(const char* serialized, Hcsr04Config& cfg) {
  int enabled = 0;
  int fullDistanceCm = HCSR04_MIN_DISTANCE_CM;
  const int fields = sscanf(serialized, "%d,%d,%d,%d,%d,%d,%d", &enabled, &cfg.triggerPin,
                            &cfg.echoPin, &cfg.minHeightCm, &cfg.maxHeightCm, &cfg.alertHeightCm,
                            &fullDistanceCm);
  if ((fields != 6 && fields != 7) || (enabled != 0 && enabled != 1)) return false;

  cfg.enabled = enabled == 1;
  // Saved configurations may predate the measurable minimum for the full distance.
  cfg.fullDistanceCm = fullDistanceCm;
  if (fullDistanceCm >= 0 && fullDistanceCm < HCSR04_MIN_DISTANCE_CM) {
    cfg.fullDistanceCm = HCSR04_MIN_DISTANCE_CM;
  }
  return hcsr04ValidCalibration(cfg);
}

struct Hcsr04Reading {
  bool valid = false;
  float distanceCm = 0, heightCm = 0;
  int fillPercent = 0;
  bool lowLevel = false;
};

inline Hcsr04Reading hcsr04ReadingFromPulse(unsigned long duration, const Hcsr04Config& cfg) {
  const float distance = duration / 58.0f;
  if (distance < HCSR04_MIN_DISTANCE_CM || distance > HCSR04_MAX_DISTANCE_CM) return {};
  const float height = fminf(cfg.maxHeightCm, fmaxf(cfg.minHeightCm, cfg.maxHeightCm - distance));
  return {true, distance, height, hcsr04FillPercent(distance, cfg.fullDistanceCm, cfg.maxHeightCm),
          height <= cfg.alertHeightCm};
}

}  // namespace firenet
