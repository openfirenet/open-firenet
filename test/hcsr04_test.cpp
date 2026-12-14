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
  config.maxHeightCm = 60;
  config.fullDistanceCm = 5;
  firenet::Hcsr04Config restored;
  check("installed settings can be read", firenet::hcsr04ParseConfig("1,14,13,4,60,10,4", restored), true);
  check("installed settings remain enabled", restored.enabled, true);
  checkInt("installed trigger pin is preserved", restored.triggerPin, 14);
  checkInt("installed echo pin is preserved", restored.echoPin, 13);
  checkInt("installed full distance is preserved", restored.fullDistanceCm, 4);
  check("old configuration remains readable", firenet::hcsr04ParseConfig("1,16,17,0,60,10", restored), true);
  checkInt("old configuration gets compatible full distance", restored.fullDistanceCm, 2);
  check("old full distance of 1 cm can be migrated", firenet::hcsr04ParseConfig("1,16,17,0,60,10,1", restored), true);
  checkInt("old full distance is raised to measurable minimum", restored.fullDistanceCm, 2);
  check("empty distance of 2 cm leaves no measurable range", firenet::hcsr04ParseConfig("1,16,17,0,2,1,1", restored), false);
  check("full distance cannot equal empty distance", firenet::hcsr04ParseConfig("1,16,17,0,60,10,60", restored), false);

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

  firenet::ExtensionManager manager;
  firenet::Hcsr04Extension sensor(manager.pinRegistry());
  manager.registerExtension(&sensor);
  const std::string id = sensor.id();
  std::string error;
  check("HC-SR04 does not need I2C", sensor.i2cAddress() == 0, true);
  check("extension can be enabled", manager.setExtensionConfig(id, true, {{"trigger_pin", "14"}, {"echo_pin", "13"}}, &error), true);
  check("I2C cannot reuse a sensor pin", manager.configureI2CPins(13, 18, &error), false);
  check("I2C can use distinct pins", manager.configureI2CPins(8, 9, &error), true);
  check("unmeasurable calibration is refused", manager.setExtensionConfig(id, true, {{"full_dist_cm", "1"}}, &error), false);
  check("invalid distance pair is refused", manager.setExtensionConfig(id, true, {{"full_dist_cm", "100"}}, &error), false);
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
      sensor.id(), sensor.name(), sensor.values()[3], device, false, topic, payload), true);
  check("low alert is discovered as a binary sensor", topic == "homeassistant/binary_sensor/test_bridge/ext_hcsr04_low_level/config", true);
  check("low alert uses the generic MQTT path", payload.find("~/ext/hcsr04/low_level") != std::string::npos, true);
  check("extension can be disabled", manager.setExtensionConfig(id, false, {}, &error), true);
  check("disabling releases its pins", manager.pinRegistry().isAvailable(13) && manager.pinRegistry().isAvailable(14), true);

  if (failures) return 1;
  puts("HC-SR04 calibration tests passed");
  return 0;
}
