#include <cassert>
#include <iostream>
#include "firenet_pin_registry.h"
#include "firenet_i2c_bus.h"
#include "firenet_extension.h"
#include "firenet_extension_manager.h"
#include "firenet_dummy_extension.h"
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
    running_ = true;
    healthy_ = true;
    status_ = "ok";
    return true;
  }
  void stop() override { running_ = false; status_ = "stopped"; }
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
    assert(!reg_tdongle_off.isAvailable(38, &err));
    assert(reg_tdongle_off.isAvailable(2, &err));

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

    // Disabling MockI2CExtension stops the I2C bus again
    assert(mgr.setExtensionConfig("mock_i2c", false, {}, &err));
    assert(!mgr.i2cBus().isReady());

    // Enable DummyExtension with offset -> check nested "values" object in jsonState()
    std::map<std::string, std::string> cfg = {{"offset", "10.0"}, {"simulate_error", "false"}};
    assert(mgr.setExtensionConfig("dummy", true, cfg, &err));
    mgr.poll();
    std::string st = mgr.jsonState();
    assert(st.find("\"extensions\":{\"dummy\":{\"enabled\":true,\"running\":true,\"healthy\":true,\"status\":\"ok\",\"values\":{\"reading\":31.50,\"alert\":true}}") != std::string::npos);

    // Auto-disable failsafe in ExtensionManager::poll()
    std::map<std::string, std::string> err_cfg = {{"offset", "0.0"}, {"simulate_error", "true"}};
    assert(mgr.setExtensionConfig("dummy", true, err_cfg, &err));
    mgr.poll();
    assert(!mgr.isEnabled("dummy"));
    assert(!dummy.isRunning());
    assert(mgr.consumeNvsDirty());
    std::string st_after = mgr.jsonState();
    assert(st_after.find("\"enabled\":false") != std::string::npos);
    assert(st_after.find("\"status\":\"Simulated sensor failure\"") != std::string::npos);
    assert(st_after.find("\"values\":{}") != std::string::npos);
  }
  std::cout << "ExtensionManager & failsafe checks: OK" << std::endl;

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

  std::cout << "\nAll extension base tests PASSED!" << std::endl;
  return 0;
}
