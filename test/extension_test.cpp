#include <cassert>
#include <cmath>
#include <iostream>
#include "firenet_pin_registry.h"
#include "firenet_i2c_bus.h"
#include "firenet_extension.h"
#include "firenet_extension_manager.h"
#include "firenet_dummy_extension.h"
#include "pellet_extension.h"
#include "firenet_mqtt.h"

namespace {
class MockI2CExtension : public firenet::Extension {
 public:
  MockI2CExtension() {
    values_ = {{"temp", "Temp", firenet::ExtensionValue::TEMPERATURE, "°C", false, 22.5f, false, true}};
  }
  const char* id() const override { return "mock_i2c"; }
  const char* name() const override { return "Mock I2C"; }
  uint8_t i2cAddress() const override { return 0x48; }
  size_t configFieldCount() const override { return 0; }
  const firenet::ConfigField* configFields() const override { return nullptr; }
  bool begin(const std::map<std::string, std::string>&, firenet::I2CBus& bus, std::string* err) override {
    if (!bus.isReady()) { if (err) *err = "bus not ready"; return false; }
    starts_++;
    running_ = true;
    healthy_ = true;
    status_ = "ok";
    return true;
  }
  void stop() override { stops_++; running_ = false; status_ = "stopped"; }
  int starts() const { return starts_; }
  int stops() const { return stops_; }
  void poll() override {}
  bool isRunning() const override { return running_; }
  bool isHealthy() const override { return healthy_; }
  const char* statusMessage() const override { return status_.c_str(); }
  size_t valueCount() const override { return values_.size(); }
  const firenet::ExtensionValue* values() const override { return values_.data(); }
 private:
  std::vector<firenet::ExtensionValue> values_;
  bool running_ = false;
  bool healthy_ = true;
  int starts_ = 0, stops_ = 0;
  std::string status_ = "not started";
};
} // namespace

int main() {
  std::cout << "Running extension & pin registry tests..." << std::endl;

  // 1. Test PinRegistry (including octal PSRAM pins 33..37)
  {
    firenet::PinRegistry reg;
    std::string err;

    assert(!reg.isAvailable(0, &err));  // Boot button
    assert(!reg.isAvailable(19, &err)); // USB CDC D-
    assert(!reg.isAvailable(20, &err)); // USB CDC D+
    assert(!reg.isAvailable(26, &err)); // SPI Flash
    for (int p = 33; p <= 37; ++p) {
      assert(!reg.isAvailable(p, &err)); // Octal PSRAM (N16R8)
    }
    assert(!reg.isAvailable(43, &err)); // UART0 TX

    assert(reg.isAvailable(2, &err));
    assert(reg.isAvailable(4, &err));

    assert(reg.reserve(2, "i2c_sda", &err));
    assert(!reg.reserve(2, "other_device", &err));
    assert(err.find("already in use by i2c_sda") != std::string::npos);

    reg.release(2);
    assert(reg.isAvailable(2, &err));

    firenet::PinRegistry reg_tdongle;
    reg_tdongle.reserveBoardDisplay("tdongle");
    assert(!reg_tdongle.isAvailable(2, &err));
    assert(!reg_tdongle.isAvailable(4, &err));
    assert(!reg_tdongle.isAvailable(38, &err));

    firenet::PinRegistry reg_tdongle_off;
    reg_tdongle_off.reserveBoardDisplay("tdongle_off");
    for (int p : {1, 2, 4, 5, 38}) assert(!reg_tdongle_off.isAvailable(p, &err));

    firenet::PinRegistry reg_pocket_off;
    reg_pocket_off.reserveBoardDisplay("pocket_dongle_off");
    for (int p = 10; p <= 14; ++p) assert(!reg_pocket_off.isAvailable(p, &err));

    // Strapping pins and GPIO numbers the ESP32-S3 does not have
    for (int p : {3, 45, 46}) assert(!reg.isAvailable(p, &err));
    for (int p = 22; p <= 25; ++p) assert(!reg.isAvailable(p, &err));
    assert(reg.isAvailable(21, &err) && reg.isAvailable(47, &err));

    firenet::PinRegistry reg_eth;
    reg_eth.reserveBoardEthernet("waveshare_s3_eth");
    assert(!reg_eth.isAvailable(14, &err));
  }
  std::cout << "PinRegistry checks: OK" << std::endl;

  // 2. Test I2CBus (unset by default, lazy start)
  {
    firenet::I2CBus bus;
    assert(!bus.isReady());
    assert(bus.sda() == -1);
    assert(bus.scl() == -1);
    assert(bus.begin(8, 9, 100000));
    assert(bus.isReady());
    bus.end();
    assert(!bus.isReady());
  }
  std::cout << "I2CBus checks: OK" << std::endl;

  // 3. Test ExtensionManager with DummyExtension & MockI2CExtension
  {
    firenet::ExtensionManager mgr;
    firenet::DummyExtension dummy;
    MockI2CExtension mock_i2c;
    mgr.registerExtension(&dummy);
    mgr.registerExtension(&mock_i2c);

    // By default I2C pins are unset and bus is NOT started
    mgr.begin();
    assert(!mgr.i2cBus().isReady());
    std::string ext_json = mgr.jsonExtensions();
    assert(ext_json.find("\"i2c\":{\"ready\":false,\"sda\":-1,\"scl\":-1}") != std::string::npos);

    // Configuring I2C pins when no I2C extension is enabled reserves pins but keeps bus idle
    std::string err;
    assert(!mgr.configureI2CPins(33, 34, &err)); // Octal PSRAM rejected
    assert(mgr.configureI2CPins(8, 9, &err));
    assert(!mgr.i2cBus().isReady());

    // Enabling MockI2CExtension starts the I2C bus
    assert(mgr.setExtensionConfig("mock_i2c", true, {}, &err));
    assert(mgr.i2cBus().isReady());
    assert(mock_i2c.isRunning());

    // The pins cannot change while an I2C extension is enabled
    assert(!mgr.configureI2CPins(10, 11, &err));
    assert(err.find("Disable the I2C extensions") != std::string::npos);
    assert(!mgr.configureI2CPins(-1, -1, &err));

    // Configuring an enabled extension again restarts it (stop, then begin)
    assert(mgr.setExtensionConfig("mock_i2c", true, {}, &err));
    assert(mock_i2c.isRunning());
    assert(mock_i2c.starts() == 2 && mock_i2c.stops() == 1);

    // Disabling MockI2CExtension stops the I2C bus again, and the pins can change
    assert(mgr.setExtensionConfig("mock_i2c", false, {}, &err));
    assert(!mgr.i2cBus().isReady());
    assert(mgr.configureI2CPins(10, 11, &err));

    // Settings: unknown keys and out-of-range or malformed values are refused, and nothing changes
    assert(!mgr.setExtensionConfig("dummy", true, {{"bogus_key", "1"}}, &err));
    assert(err == "Unknown setting: bogus_key");
    assert(!mgr.setExtensionConfig("dummy", true, {{"offset", "99"}}, &err));
    assert(!mgr.setExtensionConfig("dummy", true, {{"offset", "1.5x"}}, &err));
    assert(!mgr.setExtensionConfig("dummy", true, {{"offset", "nan"}}, &err));
    assert(!mgr.setExtensionConfig("dummy", true, {{"simulate_error", "maybe"}}, &err));
    assert(!mgr.isEnabled("dummy") && !dummy.isRunning());

    // Enable DummyExtension with offset -> check nested "values" object in jsonState()
    std::map<std::string, std::string> cfg = {{"offset", "10.0"}, {"simulate_error", "false"}};
    assert(mgr.setExtensionConfig("dummy", true, cfg, &err));
    mgr.poll(1000);
    std::string st = mgr.jsonState();
    assert(st.find("\"dummy\":{\"enabled\":true,\"running\":true,\"healthy\":true,\"fault\":false,\"status\":\"ok\",\"values\":{\"reading\":31.50,\"alert\":true}}") != std::string::npos);

    // A partial request keeps the other settings
    assert(mgr.setExtensionConfig("dummy", true, {{"simulate_error", "0"}}, &err));
    assert(mgr.jsonExtensions().find("\"key\":\"offset\"") != std::string::npos);
    assert(mgr.jsonExtensions().find("\"value\":\"10.0\"") != std::string::npos);
    assert(mgr.jsonExtensions().find("\"value\":\"false\"") != std::string::npos);

    // A failing extension is stopped and marked faulty, but stays enabled (the user's choice is not saved over)
    assert(mgr.setExtensionConfig("dummy", true, {{"simulate_error", "true"}}, &err));
    mgr.poll(2000);
    assert(mgr.isEnabled("dummy"));
    assert(!dummy.isRunning());
    assert(!mgr.consumeNvsDirty());
    std::string st_after = mgr.jsonState();
    assert(st_after.find("\"enabled\":true,\"running\":false") != std::string::npos);
    assert(st_after.find("\"fault\":true") != std::string::npos);
    assert(st_after.find("\"status\":\"Simulated sensor failure\"") != std::string::npos);
    assert(st_after.find("\"values\":{}") != std::string::npos);

    // ...and started again once its delay (30 s, then doubling) has passed
    mgr.poll(2000 + 29000);
    assert(!dummy.isRunning());
    mgr.poll(2000 + 30000);
    assert(dummy.isRunning());      // restarted; still failing, so the next poll faults it again with a longer delay
    mgr.poll(2000 + 30001);
    assert(!dummy.isRunning());
    mgr.poll(2000 + 30001 + 59000);
    assert(!dummy.isRunning());
    mgr.poll(2000 + 30001 + 60000);
    assert(dummy.isRunning());

    // Fixing the settings clears the fault
    assert(mgr.setExtensionConfig("dummy", true, {{"simulate_error", "false"}}, &err));
    mgr.poll(200000);
    assert(dummy.isRunning() && mgr.jsonState().find("\"fault\":false") != std::string::npos);
  }
  std::cout << "ExtensionManager & failsafe checks: OK" << std::endl;

  // 3b. Numbers that are not finite are written as null
  {
    assert(firenet::ExtensionManager::formatNumber(21.5f) == "21.50");
    assert(firenet::ExtensionManager::formatNumber(std::nanf("")) == "null");
    assert(firenet::ExtensionManager::formatNumber(INFINITY) == "null");
  }

  // 4. Test generic MQTT discovery for extension values
  {
    firenet::DummyExtension dummy;
    firenet::mqtt::DiscoveryDevice dev;
    dev.id = "openfirenet_aabbcc";
    dev.base = "openfirenet";
    dev.version = "5.2.0";

    std::string topic, payload;
    assert(firenet::mqtt::extensionDiscoveryEntity(dummy.id(), dummy.name(), dummy.values()[0], dev, false, topic, payload));
    assert(topic == "homeassistant/sensor/openfirenet_aabbcc/ext_dummy_reading/config");
    assert(payload.find("\"state_topic\":\"~/ext/dummy/reading\"") != std::string::npos);
    assert(payload.find("\"device_class\":\"temperature\"") != std::string::npos);

    assert(firenet::mqtt::extensionDiscoveryEntity(dummy.id(), dummy.name(), dummy.values()[1], dev, false, topic, payload));
    assert(topic == "homeassistant/binary_sensor/openfirenet_aabbcc/ext_dummy_alert/config");
    assert(payload.find("\"state_topic\":\"~/ext/dummy/alert\"") != std::string::npos);
    assert(payload.find("\"device_class\":\"problem\"") != std::string::npos);

    assert(firenet::mqtt::extensionDiscoveryEntity(dummy.id(), dummy.name(), dummy.values()[0], dev, true, topic, payload));
    assert(payload.empty());
  }
  std::cout << "Generic MQTT extension discovery checks: OK" << std::endl;

  // 5. Test PelletExtension
  {
    firenet::ExtensionManager mgr;
    firenet::PelletExtension pellet;
    mgr.registerExtension(&pellet);
    std::string err;
    assert(mgr.configureI2CPins(2, 4, &err));
    mgr.i2cBus().setMockProbeResult(true);
    std::map<std::string, std::string> cfg = {
      {"tank_height_cm", "65.0"},
      {"min_distance_cm", "10.3"},
      {"capacity_kg", "40.0"},
      {"low_threshold_percent", "20.0"}
    };
    assert(mgr.setExtensionConfig("pellet_level", true, cfg, &err));
    assert(pellet.isRunning());
    mgr.poll();
    std::string st = mgr.jsonState();
    assert(st.find("\"pellet_level\":{\"enabled\":true") != std::string::npos);
    assert(st.find("\"values\":{\"distance_cm\":") != std::string::npos);
    assert(mgr.setExtensionConfig("pellet_level", false, cfg, &err));
    assert(!pellet.isRunning());
    assert(!mgr.i2cBus().isReady());

    // Contradictory geometry config: min_distance_cm >= tank_height_cm must be rejected
    std::map<std::string, std::string> bad_cfg = {
      {"tank_height_cm", "20.0"},
      {"min_distance_cm", "30.0"},
      {"capacity_kg", "40.0"},
      {"low_threshold_percent", "20.0"}
    };
    assert(!pellet.begin(bad_cfg, mgr.i2cBus(), &err));
    assert(!pellet.isRunning());
    assert(!pellet.isHealthy());
    assert(err.find("Min distance must be smaller than tank height") != std::string::npos);
  }
  std::cout << "PelletExtension checks: OK" << std::endl;

  std::cout << "\nAll extension base tests PASSED!" << std::endl;
  return 0;
}
