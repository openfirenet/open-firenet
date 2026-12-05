// firenet_mqtt.h -- Arduino-free helpers of the MQTT feature, tested on the host (test/mqtt_test.cpp). The MQTT
// client itself is Espressif's esp-mqtt, shipped with the ESP32 core (see the MQTT section of open-firenet.ino).
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "firenet_extension.h"

namespace firenet {
namespace mqtt {

// Walks {"section":{"key":value,...},...} and calls f(section, key, value) once per value, in order, without
// allocating: the three views point into `json`. String values lose their quotes. Top-level scalars and deeper levels
// are ignored. f returns false to stop the walk.
template <class F>
inline void forEachValue(std::string_view json, F&& f) {
  auto ws = [&](size_t& p) { while (p < json.size() && (json[p] == ' ' || json[p] == '\n' || json[p] == '\t' || json[p] == '\r')) p++; };
  auto str = [&](size_t& p, std::string_view& v) {        // p on the opening quote; leaves p after the closing one
    size_t e = p + 1;                                     // an escaped quote (\") does not end the string
    while (e < json.size() && json[e] != '"') e += (json[e] == '\\') ? 2 : 1;
    if (e >= json.size()) return false;
    v = json.substr(p + 1, e - p - 1); p = e + 1; return true;
  };
  std::string_view section;
  int depth = 0;
  size_t p = 0;
  while (p < json.size()) {
    char c = json[p];
    if (c == '{') { depth++; p++; continue; }
    if (c == '}') { depth--; if (depth == 1) section = std::string_view(); p++; continue; }
    if (c != '"') { p++; continue; }
    std::string_view key, val;
    if (!str(p, key)) return;
    ws(p);
    if (p >= json.size() || json[p] != ':') continue;
    p++; ws(p);
    if (p >= json.size()) return;
    if (json[p] == '{') { if (depth == 1) section = key; continue; }
    if (json[p] == '"') { if (!str(p, val)) return; }
    else { size_t e = json.find_first_of(",}", p); if (e == std::string_view::npos) e = json.size(); val = json.substr(p, e - p); p = e; }
    if (depth == 2 && !section.empty() && !f(section, key, val)) return;
  }
}

// The same walk collected as ("section/key", value) pairs: one MQTT topic per value.
inline void flattenSections(std::string_view json, std::vector<std::pair<std::string, std::string>>& out) {
  forEachValue(json, [&](std::string_view section, std::string_view key, std::string_view val) {
    out.emplace_back(std::string(section) + "/" + std::string(key), std::string(val));
    return true;
  });
}

// What was last published, kept as hashes instead of copies of the topics and values: one block of 16 bytes per topic
// instead of two strings and a map node. The topic is a 64-bit hash of "section/key", the value a 32-bit hash; a
// collision would only delay an update to the next full refresh (every 60 s).
class SentValues {
 public:
  static uint64_t topicHash(std::string_view section, std::string_view key) {
    uint64_t h = 1469598103934665603ULL;
    for (char c : section) { h ^= (uint8_t)c; h *= 1099511628211ULL; }
    h ^= (uint8_t)'/'; h *= 1099511628211ULL;
    for (char c : key) { h ^= (uint8_t)c; h *= 1099511628211ULL; }
    return h;
  }
  static uint32_t valueHash(std::string_view v) {
    uint32_t h = 2166136261u;
    for (char c : v) { h ^= (uint8_t)c; h *= 16777619u; }
    return h;
  }
  bool same(uint64_t topic, uint32_t value) const {
    auto it = find(topic);
    return it != items_.end() && it->first == topic && it->second == value;
  }
  void set(uint64_t topic, uint32_t value) {
    auto it = find(topic);
    if (it != items_.end() && it->first == topic) it->second = value;
    else items_.insert(it, {topic, value});
  }
  void clear() { items_.clear(); }
  void reserve(size_t n) { items_.reserve(n); }
  size_t size() const { return items_.size(); }
 private:
  std::vector<std::pair<uint64_t, uint32_t>> items_;     // sorted by topic hash
  std::vector<std::pair<uint64_t, uint32_t>>::const_iterator find(uint64_t topic) const {
    return std::lower_bound(items_.begin(), items_.end(), topic, [](const std::pair<uint64_t, uint32_t>& a, uint64_t b) { return a.first < b; });
  }
  std::vector<std::pair<uint64_t, uint32_t>>::iterator find(uint64_t topic) {
    return std::lower_bound(items_.begin(), items_.end(), topic, [](const std::pair<uint64_t, uint32_t>& a, uint64_t b) { return a.first < b; });
  }
};

// Name/value pairs commanded by a message: the JSON or "k=v;" payload of <base>/set, or the single value of
// <base>/set/<name>. Empty for any other topic. The split of the payload is left to the caller (firenet_api.h).
inline bool commandTopic(const std::string& base, const std::string& topic, std::string& name) {
  const std::string set = base + "/set";
  if (topic == set) { name.clear(); return true; }
  if (topic.size() > set.size() + 1 && topic.compare(0, set.size() + 1, set + "/") == 0) { name = topic.substr(set.size() + 1); return true; }
  return false;
}

// ---- Home Assistant MQTT discovery (issue #54)
// One retained configuration message per entity, under homeassistant/<component>/<device id>/<key>/config. The
// entities read the per-value topics (<base>/sensors/..., <base>/controls/...) and command <base>/set/<name>.
struct DiscoveryDevice {
  std::string id;        // unique and stable, e.g. "openfirenet_45eac8"
  std::string base;      // base topic
  std::string model;     // stove model name, empty while unknown
  std::string version;   // bridge firmware version
  std::string url;       // configuration URL, e.g. "http://192.168.1.50"
  std::string make = "RIKA";   // "RIKA" or "ANIMO"
};

namespace detail {
struct Entity { const char* component; const char* key; const char* name; const char* config; };

// The values published as "null" (unknown) are turned into "None", which Home Assistant reads as "unknown".
#define OF_NULLABLE "\"value_template\":\"{{ None if value == 'null' else value }}\","
#define OF_BOOL "\"payload_on\":\"true\",\"payload_off\":\"false\","
#define OF_DIAG "\"entity_category\":\"diagnostic\","

// "~" is the base topic (Home Assistant expands it in every topic of the message).
static const Entity ENTITIES[] = {
  {"climate", "stove", nullptr,
   "\"modes\":[\"off\",\"heat\"],"
   "\"mode_state_topic\":\"~/controls/on\",\"mode_state_template\":\"{{ 'heat' if value == 'true' else 'off' }}\","
   "\"mode_command_topic\":\"~/set/on\",\"mode_command_template\":\"{{ 'true' if value == 'heat' else 'false' }}\","
   "\"temperature_state_topic\":\"~/controls/target_temperature\",\"temperature_command_topic\":\"~/set/target_temperature\","
   "\"current_temperature_topic\":\"~/sensors/room_temperature\","
   "\"current_temperature_template\":\"{{ None if value == 'null' else value }}\","
   "\"preset_modes\":[\"manual\",\"auto\",\"comfort\"],"
   "\"preset_mode_state_topic\":\"~/controls/mode\",\"preset_mode_command_topic\":\"~/set/mode\","
   "\"action_topic\":\"~/state\","
   "\"action_template\":\"{% if not value_json.controls.on %}off{% elif value_json.stove.is_burning %}heating{% else %}idle{% endif %}\","
   "\"min_temp\":14,\"max_temp\":28,\"temp_step\":1,\"temperature_unit\":\"C\","},

  {"number", "power_percent", "Heating Power",
   "\"state_topic\":\"~/controls/power_percent\",\"command_topic\":\"~/set/power_percent\","
   "\"min\":30,\"max\":100,\"step\":5,\"unit_of_measurement\":\"%\",\"icon\":\"mdi:fire\","},
  {"number", "setback_temperature", "Setback Temperature",
   "\"state_topic\":\"~/controls/setback_temperature\",\"command_topic\":\"~/set/setback_temperature\","
   "\"min\":10,\"max\":25,\"step\":0.5,\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"entity_category\":\"config\","},
  {"number", "frost_protection_temperature", "Frost Protection Temperature",
   "\"state_topic\":\"~/controls/frost_protection_temperature\",\"command_topic\":\"~/set/frost_protection_temperature\","
   "\"min\":4,\"max\":10,\"step\":1,\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"entity_category\":\"config\","},
  {"number", "room_temperature_offset", "Room Temperature Offset",
   "\"state_topic\":\"~/controls/room_temperature_offset\",\"command_topic\":\"~/set/room_temperature_offset\","
   "\"min\":-4,\"max\":4,\"step\":0.1,\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"entity_category\":\"config\","},

  {"switch", "heating_schedule", "Heating Schedule",
   "\"state_topic\":\"~/controls/heating_times_active\",\"command_topic\":\"~/set/heating_times_active\"," OF_BOOL
   "\"icon\":\"mdi:calendar-clock\","},
  {"switch", "frost_protection", "Frost Protection",
   "\"state_topic\":\"~/controls/frost_protection_active\",\"command_topic\":\"~/set/frost_protection_active\"," OF_BOOL
   "\"icon\":\"mdi:snowflake\","},
  {"switch", "eco_mode", "Eco Mode",
   "\"state_topic\":\"~/controls/eco_mode\",\"command_topic\":\"~/set/eco_mode\"," OF_BOOL "\"icon\":\"mdi:leaf\","},

  {"sensor", "room_temperature", "Room Temperature",
   "\"state_topic\":\"~/sensors/room_temperature\"," OF_NULLABLE
   "\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"state_class\":\"measurement\","},
  {"sensor", "combustion_temperature", "Combustion Chamber Temperature",
   "\"state_topic\":\"~/sensors/combustion_temperature\","
   "\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"state_class\":\"measurement\","},
  {"sensor", "board_temperature", "Board Temperature",
   "\"state_topic\":\"~/sensors/board_temperature\","
   "\"unit_of_measurement\":\"°C\",\"device_class\":\"temperature\",\"state_class\":\"measurement\"," OF_DIAG},
  {"sensor", "pellets_total_kg", "Pellets Consumed",
   "\"state_topic\":\"~/sensors/pellets_total_kg\"," OF_NULLABLE
   "\"unit_of_measurement\":\"kg\",\"device_class\":\"weight\",\"state_class\":\"total_increasing\","},
  {"sensor", "pellet_hours", "Pellet Operating Hours",
   "\"state_topic\":\"~/sensors/pellet_hours\"," OF_NULLABLE
   "\"unit_of_measurement\":\"h\",\"device_class\":\"duration\",\"state_class\":\"total_increasing\","},
  {"sensor", "log_runtime", "Split Log Operating Time",
   "\"state_topic\":\"~/sensors/log_runtime\"," OF_NULLABLE
   "\"unit_of_measurement\":\"min\",\"device_class\":\"duration\",\"state_class\":\"total_increasing\",\"icon\":\"mdi:fireplace\","},
  {"sensor", "service_countdown_kg", "Service Countdown",
   "\"state_topic\":\"~/sensors/service_countdown_kg\"," OF_NULLABLE "\"unit_of_measurement\":\"kg\",\"device_class\":\"weight\","},
  {"sensor", "ignition_count", "Ignitions",
   "\"state_topic\":\"~/sensors/ignition_count\"," OF_NULLABLE "\"state_class\":\"total_increasing\",\"icon\":\"mdi:fire-alert\"," OF_DIAG},
  {"sensor", "on_off_cycles", "On/Off Cycles",
   "\"state_topic\":\"~/sensors/on_off_cycles\"," OF_NULLABLE "\"state_class\":\"total_increasing\",\"icon\":\"mdi:power-cycle\"," OF_DIAG},
  {"sensor", "fan_speed_rpm", "Flue Draft Fan Speed",
   "\"state_topic\":\"~/sensors/fan_speed_rpm\",\"unit_of_measurement\":\"rpm\",\"state_class\":\"measurement\",\"icon\":\"mdi:fan\"," OF_DIAG},
  {"sensor", "power_actual_percent", "Actual Heating Power",
   "\"state_topic\":\"~/sensors/power_actual_percent\",\"unit_of_measurement\":\"%\",\"state_class\":\"measurement\",\"icon\":\"mdi:fire\","},
  {"sensor", "auger_speed_rpm", "Pellet Auger Speed",
   "\"state_topic\":\"~/sensors/auger_speed_rpm\",\"unit_of_measurement\":\"rpm\",\"state_class\":\"measurement\",\"icon\":\"mdi:screw-lag\"," OF_DIAG},
  {"sensor", "air_flaps_percent", "Air Flaps",
   "\"state_topic\":\"~/sensors/air_flaps_percent\"," OF_NULLABLE
   "\"unit_of_measurement\":\"%\",\"state_class\":\"measurement\","},
  {"sensor", "air_flaps_target_percent", "Air Flaps Target",
   "\"state_topic\":\"~/sensors/air_flaps_target_percent\"," OF_NULLABLE
   "\"unit_of_measurement\":\"%\",\"state_class\":\"measurement\","},
  {"sensor", "stove_state", "Stove State",
   "\"state_topic\":\"~/stove/state\",\"device_class\":\"enum\","
   "\"options\":[\"off\",\"standby\",\"ignition\",\"flame_start\",\"heating\",\"cleaning\",\"burn_off\",\"splitlog\",\"splitlog_check\",\"splitlog_refuel\",\"splitlog_no_refuel\",\"unknown\"],"
   "\"icon\":\"mdi:fireplace\","},
  {"sensor", "error_code", "Error Code", "\"state_topic\":\"~/stove/error_code\"," OF_DIAG},
  {"sensor", "error_sub", "Error Sub-code", "\"state_topic\":\"~/stove/error_sub\"," OF_DIAG},
  {"sensor", "warning_code", "Warning Code", "\"state_topic\":\"~/stove/warning_code\"," OF_DIAG},

  {"binary_sensor", "burning", "Combustion Active",
   "\"state_topic\":\"~/stove/is_burning\"," OF_BOOL "\"icon\":\"mdi:fire\","},
  {"binary_sensor", "problem", "Stove Error",
   "\"state_topic\":\"~/stove/has_error\"," OF_BOOL "\"device_class\":\"problem\","},
  {"binary_sensor", "external_request", "External Request",
   "\"state_topic\":\"~/sensors/external_request\"," OF_BOOL "\"icon\":\"mdi:electric-switch\"," OF_DIAG},
  // Last one: it tells whether the stove is linked, so it must not depend on that link to be available.
  {"binary_sensor", "connected", "Connected",
   "\"state_topic\":\"~/device/connected\"," OF_BOOL "\"device_class\":\"connectivity\"," OF_DIAG},
};
#undef OF_NULLABLE
#undef OF_BOOL
#undef OF_DIAG

inline std::string jsonEscape(const std::string& in) {
  std::string out;
  for (char c : in) {
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((unsigned char)c >= 0x20) out += c;
  }
  return out;
}
}  // namespace detail

inline size_t discoveryCount() { return sizeof(detail::ENTITIES) / sizeof(detail::ENTITIES[0]); }

// Topic and configuration message of entity i. With remove = true the message is empty, which deletes the entity
// from Home Assistant. Returns false past the last entity.
inline bool discoveryEntity(size_t i, const DiscoveryDevice& dev, bool remove, std::string& topic, std::string& payload) {
  if (i >= discoveryCount()) return false;
  const detail::Entity& e = detail::ENTITIES[i];
  topic = std::string("homeassistant/") + e.component + "/" + dev.id + "/" + e.key + "/config";
  payload.clear();
  if (remove) return true;
  const bool linkEntity = std::string(e.key) == "connected";
  payload = "{\"~\":\"" + detail::jsonEscape(dev.base) + "\",";
  payload += e.name ? "\"name\":\"" + std::string(e.name) + "\"," : std::string("\"name\":null,");
  payload += "\"unique_id\":\"" + dev.id + "_" + e.key + "\",";
  payload += e.config;
  // Available while the bridge is online and, except for the link sensor itself, while the stove is linked.
  payload += "\"availability\":[{\"topic\":\"~/availability\"}";
  if (!linkEntity) payload += ",{\"topic\":\"~/device/connected\",\"payload_available\":\"true\",\"payload_not_available\":\"false\"}";
  payload += "],\"availability_mode\":\"all\",";
  // The device is described in every message: Home Assistant may read them in any order.
  payload += "\"device\":{\"identifiers\":[\"" + dev.id + "\"],\"name\":\"Open Firenet\",\"manufacturer\":\"" + detail::jsonEscape(dev.make) + "\",\"model\":\"" +
             detail::jsonEscape(dev.model.empty() ? "Pellet stove" : dev.model) + "\"";
  if (!dev.version.empty()) payload += ",\"sw_version\":\"" + detail::jsonEscape(dev.version) + "\"";
  if (!dev.url.empty()) payload += ",\"configuration_url\":\"" + detail::jsonEscape(dev.url) + "\"";
  payload += "}}";
  return true;
}

// Home Assistant MQTT discovery for a single extension value at ~/ext/<ext_id>/<val.key>.
// Available while the bridge is online (independent of the stove link).
inline bool extensionDiscoveryEntity(const char* ext_id, const char* ext_name, const ExtensionValue& val,
                                     const DiscoveryDevice& dev, bool remove,
                                     std::string& topic, std::string& payload) {
  if (!ext_id || !ext_id[0] || !val.key || !val.key[0]) return false;
  const char* component = val.is_binary ? "binary_sensor" : "sensor";
  const std::string key = std::string("ext_") + ext_id + "_" + val.key;
  topic = std::string("homeassistant/") + component + "/" + dev.id + "/" + key + "/config";
  payload.clear();
  if (remove) return true;

  std::string label = (ext_name && ext_name[0]) ? (std::string(ext_name) + " ") : std::string();
  label += (val.label && val.label[0]) ? val.label : val.key;

  payload = "{\"~\":\"" + detail::jsonEscape(dev.base) + "\",";
  payload += "\"name\":\"" + detail::jsonEscape(label) + "\",";
  payload += "\"unique_id\":\"" + dev.id + "_" + detail::jsonEscape(key) + "\",";
  payload += "\"state_topic\":\"~/ext/" + detail::jsonEscape(ext_id) + "/" + detail::jsonEscape(val.key) + "\",";
  payload += "\"value_template\":\"{{ None if value == 'null' else value }}\",";
  if (val.is_binary) {
    payload += "\"payload_on\":\"true\",\"payload_off\":\"false\",";
    if (val.kind == ExtensionValue::BINARY_ALERT) {
      payload += "\"device_class\":\"problem\",";
    }
  } else {
    if (val.unit && val.unit[0]) {
      payload += "\"unit_of_measurement\":\"" + detail::jsonEscape(val.unit) + "\",";
    }
    payload += "\"state_class\":\"measurement\",";
    switch (val.kind) {
      case ExtensionValue::DISTANCE: payload += "\"device_class\":\"distance\","; break;
      case ExtensionValue::MASS: payload += "\"device_class\":\"weight\","; break;
      case ExtensionValue::TEMPERATURE: payload += "\"device_class\":\"temperature\","; break;
      case ExtensionValue::HUMIDITY: payload += "\"device_class\":\"humidity\","; break;
      default: break;
    }
  }
  payload += "\"availability\":[{\"topic\":\"~/availability\"}],";
  payload += "\"device\":{\"identifiers\":[\"" + dev.id + "\"],\"name\":\"Open Firenet\",\"manufacturer\":\"" + detail::jsonEscape(dev.make) + "\",\"model\":\"" +
             detail::jsonEscape(dev.model.empty() ? "Pellet stove" : dev.model) + "\"";
  if (!dev.version.empty()) payload += ",\"sw_version\":\"" + detail::jsonEscape(dev.version) + "\"";
  if (!dev.url.empty()) payload += ",\"configuration_url\":\"" + detail::jsonEscape(dev.url) + "\"";
  payload += "}}";
  return true;
}

}  // namespace mqtt
}  // namespace firenet
