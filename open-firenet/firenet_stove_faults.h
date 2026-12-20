// The stove's error and warning codes are sets of bits, one per fault. These tables name them, from the highest bit
// down as the stove does, with the same keys as the web page and the Home Assistant integration (issues #189 and
// openfirenet/open-firenet-ha#88); the small screen shows the first one in its own short words (firenet_display_text.h).
#pragma once
#include <cstddef>

namespace firenet {
namespace faults {

struct Bit { long mask; const char* key; };

// Errors, firmware 2.26 and later (read in the 2.27 code, same bits in the 2.28).
static const Bit ERRORS[] = {
  {0x40000, "display_communication"}, {0x20000, "overheated"}, {0x10000, "not_in_position"}, {0x8000, "flue_fan"},
  {0x4000, "low_pressure"}, {0x2000, "pressure_sensor"}, {0x1000, "air_flaps"}, {0x800, "insertion_motor"},
  {0x400, "discharge_motor"}, {0x200, "flaps"}, {0x100, "flame_sensor"}, {0x80, "grate"}, {0x40, "lid_or_door_open"},
  {0x20, "door_open"}, {0x10, "lid_open"}, {0x8, "not_ignited"}, {0x4, "combustion_sensor"}, {0x2, "room_sensor"},
  {0x1, "no_pellets"},
};
// Errors, firmware 2.25 and older (numeric link): another layout.
static const Bit ERRORS_225[] = {
  {0x100000, "display_communication"}, {0x40000, "not_in_position"}, {0x20000, "air_flaps_communication"},
  {0x10000, "insertion_motor_communication"}, {0x8000, "discharge_motor_communication"}, {0x4000, "overheated"},
  {0x2000, "low_pressure"}, {0x1000, "flue_fan"}, {0x800, "flaps"}, {0x400, "air_flaps"}, {0x200, "insertion_motor_blocked"},
  {0x100, "discharge_motor_blocked"}, {0x80, "insertion_motor"}, {0x40, "discharge_motor"}, {0x20, "flame_sensor"},
  {0x10, "grate"}, {0x8, "not_ignited"}, {0x4, "door_open"}, {0x2, "lid_open"}, {0x1, "no_pellets"},
};
// Warnings, firmware 2.26 and later: the stove's own list (2.27 code), except 0x80, which a 2.29 stove sets while its
// flue gas flap is open (seen on a PARO); on 2.26 / 2.27 the list names it "stove not in position".
static const Bit WARNINGS[] = {
  {0x80, "flue_gas_flap"}, {0x40, "flaps_open"}, {0x20, "air_flaps_calibrating"}, {0x10, "low_pressure"},
  {0x8, "lid_or_door_open"}, {0x4, "door_open"}, {0x2, "lid_open"}, {0x1, "room_sensor_lost"},
};
// Warnings, firmware 2.25 and older: its two known bits.
static const Bit WARNINGS_225[] = { {0x2, "lid_open"}, {0x1, "room_sensor_lost"} };

template <size_t N>
inline const char* first(const Bit (&table)[N], long code) {
  for (const Bit& b : table) if (code & b.mask) return b.key;
  return code ? "other" : nullptr;
}

// The first error of a code: nullptr without an error, "other" when no bit of the code is known.
inline const char* firstError(long code, bool numericLink) {
  return numericLink ? first(ERRORS_225, code) : first(ERRORS, code);
}

// The first warning: `v1` for a stove on 2.26 / 2.27, `lidOpen` for the lid input (some stoves report it without the
// warning).
inline const char* firstWarning(long code, bool numericLink, bool v1, bool lidOpen) {
  const char* k = numericLink ? first(WARNINGS_225, code) : first(WARNINGS, code);
  if (k && v1 && !numericLink && (code & 0x80)) k = "not_in_position";
  if ((!k || k[0] == 'o') && lidOpen) return "lid_open";      // nothing, or only bits no table names
  return k;
}

}  // namespace faults
}  // namespace firenet
