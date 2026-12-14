#pragma once
#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include "firenet_i2c_bus.h"

#ifdef ARDUINO
class Preferences;
#endif

namespace firenet {

// One setting of an extension. The key is also its NVS key: at most 15 characters, and not "id", "enabled", "sda",
// "scl", "i2c_sda" or "i2c_scl" (those names are taken by /api/extensions). Values are checked against the type and
// min_val..max_val before they are stored; strings are limited to 64 characters.
struct ConfigField {
  enum Type { INT, FLOAT, BOOL, STRING };
  const char* key;
  const char* label;
  Type type;
  const char* default_val;
  const char* unit;
  float min_val;
  float max_val;
};

struct ExtensionValue {
  enum Kind {
    GENERIC,
    DISTANCE,
    PERCENT,
    MASS,
    TEMPERATURE,
    HUMIDITY,
    BINARY_ALERT
  };

  const char* key;
  const char* label;
  Kind kind;
  const char* unit;
  bool is_binary;
  float num_val;
  bool bool_val;
  bool valid;
};

class Extension {
 public:
  virtual ~Extension() = default;

  // Unique identifier for this extension, e.g. "pellet_level"
  virtual const char* id() const = 0;

  // Human-readable display name, e.g. "Pellet Level Sensor"
  virtual const char* name() const = 0;

  // Optional I2C 7-bit slave address, or 0 if not an I2C device
  virtual uint8_t i2cAddress() const { return 0; }

  // Configuration schema for this extension
  virtual size_t configFieldCount() const = 0;
  virtual const ConfigField* configFields() const = 0;
  virtual bool validateConfig(const std::map<std::string, std::string>&, bool, std::string*) const { return true; }
#ifdef ARDUINO
  // Called with this extension's defaults when it has no saved extension settings.
  virtual void loadLegacyConfig(Preferences&, bool&, std::map<std::string, std::string>&) {}
#endif

  // Lifecycle. begin(), stop() and poll() run in loop(), under ExtensionManager's lock, next to the link with the stove:
  // they must return quickly. begin() may probe the device once; stop() must wait until the extension's own task (if
  // any) has stopped using the bus. poll() MUST NOT block (no I2C transfers or delays): sensor reads belong in the
  // extension's own task, and poll() copies the last result into the values and the status, which must only change
  // there (they are read under the manager's lock, which the extension's task does not hold).
  virtual bool begin(const std::map<std::string, std::string>& config, I2CBus& bus, std::string* error_msg) = 0;
  virtual void stop() = 0;
  virtual void poll() = 0;

  // Status & Health
  virtual bool isRunning() const = 0;
  virtual bool isHealthy() const = 0;
  virtual const char* statusMessage() const = 0;

  // Output telemetry
  virtual size_t valueCount() const = 0;
  virtual const ExtensionValue* values() const = 0;
};

} // namespace firenet
