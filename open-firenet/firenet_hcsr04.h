#pragma once

#include <algorithm>
#include <array>
#include <math.h>

namespace firenet {

constexpr int HCSR04_MIN_DISTANCE_CM = 2;
constexpr int HCSR04_MAX_DISTANCE_CM = 400;

struct Hcsr04Config {
  int triggerPin = 16, echoPin = 17;
  int emptyDistanceCm = 100;
  int fullDistanceCm = HCSR04_MIN_DISTANCE_CM;
  int alertPercent = 10;
};

inline bool hcsr04ValidCalibration(const Hcsr04Config& cfg) {
  return cfg.fullDistanceCm >= HCSR04_MIN_DISTANCE_CM &&
         cfg.fullDistanceCm < cfg.emptyDistanceCm &&
         cfg.emptyDistanceCm <= HCSR04_MAX_DISTANCE_CM;
}

inline int hcsr04FillPercent(float distanceCm, int fullDistanceCm, int emptyDistanceCm) {
  const float percent = (emptyDistanceCm - distanceCm) * 100.0f /
                        (emptyDistanceCm - fullDistanceCm);
  if (percent <= 0.0f) return 0;
  if (percent >= 100.0f) return 100;
  return (int)lroundf(percent);
}

struct Hcsr04Reading {
  bool valid = false;
  float distanceCm = 0;
  int fillPercent = 0;
  bool lowLevel = false;
};

inline Hcsr04Reading hcsr04ReadingFromPulse(unsigned long duration, const Hcsr04Config& cfg) {
  const float distance = duration / 58.0f;
  if (distance < HCSR04_MIN_DISTANCE_CM || distance > HCSR04_MAX_DISTANCE_CM) return {};
  const int fill = hcsr04FillPercent(distance, cfg.fullDistanceCm, cfg.emptyDistanceCm);
  return {true, distance, fill, fill <= cfg.alertPercent};
}

// One sample per second. A majority of four follows a refill or a real drop,
// while isolated reflections cannot directly change the level or alarm.
class Hcsr04Filter {
 public:
  Hcsr04Reading push(unsigned long duration, const Hcsr04Config& cfg) {
    if (!hcsr04ReadingFromPulse(duration, cfg).valid) {
      count_ = next_ = 0;
      return {};  // Never publish stale data when the echo is lost.
    }
    pulses_[next_] = duration;
    next_ = (next_ + 1) % pulses_.size();
    if (count_ < pulses_.size()) ++count_;

    // During startup use the largest odd prefix to avoid averaging two echoes.
    auto sorted = pulses_;
    const size_t n = count_ % 2 ? count_ : count_ - 1;
    std::sort(sorted.begin(), sorted.begin() + n);
    return hcsr04ReadingFromPulse(sorted[n / 2], cfg);
  }

 private:
  std::array<unsigned long, 7> pulses_{};
  size_t count_ = 0;
  size_t next_ = 0;
};

}  // namespace firenet
