#include "firenet_hcsr04.h"
#include "firenet_hcsr04_extension.h"
#include "firenet_extension_manager.h"
#include "firenet_mqtt.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(const char* name, bool actual, bool expected) {
  if (actual == expected) return;
  printf("FAIL %s: got %s, expected %s\n", name, actual ? "true" : "false", expected ? "true" : "false");
  failures++;
}

static void checkInt(const char* name, int actual, int expected) {
  if (actual == expected) return;
  printf("FAIL %s: got %d, expected %d\n", name, actual, expected);
  failures++;
}

int main() {
  checkInt("empty hopper", firenet::hcsr04FillPercent(60.0f, 5, 60), 0);
  checkInt("half full", firenet::hcsr04FillPercent(32.5f, 5, 60), 50);
  checkInt("full at calibrated distance", firenet::hcsr04FillPercent(5.0f, 5, 60), 100);
  checkInt("closer than full calibration", firenet::hcsr04FillPercent(2.0f, 5, 60), 100);

  firenet::Hcsr04Config config;
  config.emptyDistanceCm = 60;
  config.fullDistanceCm = 1;
  check("new calibration rejects full distance below 2 cm", firenet::hcsr04ValidCalibration(config), false);
  config.fullDistanceCm = 2;
  check("new calibration accepts the 2 cm minimum", firenet::hcsr04ValidCalibration(config), true);
  const auto empty = firenet::hcsr04ReadingFromPulse(60 * 58, config);
  check("empty reading valid", empty.valid, true);
  checkInt("empty reading is 0 percent", empty.fillPercent, 0);
  check("empty reading still raises the alert", empty.lowLevel, true);
  check("missing echo is invalid", firenet::hcsr04ReadingFromPulse(0, config).valid, false);
  const auto full = firenet::hcsr04ReadingFromPulse(2 * 58, config);
  checkInt("full reading is 100 percent", full.fillPercent, 100);
  check("full reading clears alert", full.lowLevel, false);
  config.emptyDistanceCm = 52;
  config.alertPercent = 20;
  const auto atThreshold = firenet::hcsr04ReadingFromPulse(42 * 58, config);
  checkInt("reading at threshold shows 20 percent", atThreshold.fillPercent, 20);
  check("reading at threshold raises alert", atThreshold.lowLevel, true);
  check("reading above threshold clears alert", firenet::hcsr04ReadingFromPulse(41 * 58, config).lowLevel, false);

  firenet::ExtensionManager manager;
  firenet::Hcsr04Extension sensor(manager.pinRegistry());
  manager.registerExtension(&sensor);
  const std::string id = sensor.id();
  std::string error;
  check("HC-SR04 does not need I2C", sensor.i2cAddress() == 0, true);
  check("extension can be enabled", manager.setExtensionConfig(id, true, {
      {"trigger_pin", "14"}, {"echo_pin", "13"}, {"empty_dist_cm", "60"}, {"alert_percent", "20"}
  }, &error), true);
  check("I2C cannot reuse a sensor pin", manager.configureI2CPins(13, 18, &error), false);
  check("I2C can use distinct pins", manager.configureI2CPins(8, 9, &error), true);
  check("unmeasurable calibration is refused", manager.setExtensionConfig(id, true, {{"full_dist_cm", "1"}}, &error), false);
  check("equal full and empty distances are refused", manager.setExtensionConfig(id, true, {{"full_dist_cm", "60"}}, &error), false);
  check("threshold above 100 percent is refused", manager.setExtensionConfig(id, true, {{"alert_percent", "101"}}, &error), false);
  check("conflicting pin is refused", manager.setExtensionConfig(id, true, {{"echo_pin", "8"}}, &error), false);
  check("invalid settings leave the sensor enabled", manager.isEnabled(id) && sensor.isRunning(), true);
  check("invalid settings leave original pin reserved", manager.pinRegistry().getOwner(13) != nullptr, true);
  const auto state = manager.jsonState();
  check("extension status uses the generic state", state.find("\"hcsr04\":{") != std::string::npos, true);
  check("missing measurement is represented as null", state.find("\"fill_percent\":null") != std::string::npos, true);
  check("missing alert is represented as null", state.find("\"low_level\":null") != std::string::npos, true);

  firenet::mqtt::DiscoveryDevice device;
  device.id = "test_bridge";
  device.base = "openfirenet";
  std::string topic, payload;
  check("low alert has Home Assistant discovery", firenet::mqtt::extensionDiscoveryEntity(
      sensor.id(), sensor.name(), sensor.values()[2], device, false, topic, payload), true);
  check("low alert is discovered as a binary sensor", topic == "homeassistant/binary_sensor/test_bridge/ext_hcsr04_low_level/config", true);
  check("low alert uses the generic MQTT path", payload.find("~/ext/hcsr04/low_level") != std::string::npos, true);
  check("extension can be disabled", manager.setExtensionConfig(id, false, {}, &error), true);
  check("disabling releases its pins", manager.pinRegistry().isAvailable(13) && manager.pinRegistry().isAvailable(14), true);

  if (failures) return 1;
  puts("HC-SR04 calibration tests passed");
  return 0;
}
