// The error and warning tables of the small screen (firenet_stove_faults.h) and their short words
// (firenet_display_text.h): the first fault of a code, a name for every key in every language, and only characters
// the screen's fonts hold.
#include <cstdio>
#include <cstring>
#include <string>
#include "firenet_stove_faults.h"
#include "firenet_display_text.h"
#include "firenet_display_assets.h"

using namespace firenet;
static int failures = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("ECHEC: %s\n", what); failures++; }
}
static bool same(const char* a, const char* b) { return a && b ? std::strcmp(a, b) == 0 : a == b; }

// The characters above 127 that the fonts hold (tools/gen_display_assets.py, LATIN).
static const char* LATIN = "àâäçéèêëîïôöùûüÀÂÄÇÉÈÊËÎÏÔÖÙÛÜßìòÌÒáíóúñÁÍÓÚÑ¿¡";

static bool fontHolds(const char* s) {
  for (const unsigned char* p = (const unsigned char*)s; *p; ) {
    if (*p < 0x80) { p++; continue; }
    int n = (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : 4;
    std::string ch((const char*)p, n);
    if (!std::strstr(LATIN, ch.c_str())) return false;
    p += n;
  }
  return true;
}

// The alert screen's text block (firenet_display.h, textBlock): beside the icon, 160 - 6 - (6 + 34 + 10) = 104 pixels;
// the medium font, else the small one, else the small one on at most three lines cut at spaces.
static int width(const screen::Font& f, const char* s) {
  int w = 0;
  for (const unsigned char* p = (const unsigned char*)s; *p; ) {
    unsigned char u = *p++;
    if (u == 0xC3 && *p) u = (unsigned char)(0xC0 + (*p++ - 0x80));
    if (u < f.first || u > f.last) u = ' ';
    w += f.glyphs[u - f.first].adv;
  }
  return w;
}
static bool fitsAlert(const char* s) {
  const int avail = 160 - 6 - (6 + screen::ICON_SIZE + 10);
  if (width(screen::FONT_MEDIUM, s) <= avail || width(screen::FONT_SMALL, s) <= avail) return true;
  int lines = 0; std::string cur, rest = s;
  while (!rest.empty()) {
    size_t sp = rest.find(' '); std::string word = rest.substr(0, sp); rest = sp == std::string::npos ? "" : rest.substr(sp + 1);
    if (width(screen::FONT_SMALL, word.c_str()) > avail) return false;
    std::string trial = cur.empty() ? word : cur + " " + word;
    if (!cur.empty() && width(screen::FONT_SMALL, trial.c_str()) > avail) { lines++; cur = word; } else cur = trial;
  }
  return lines + 1 <= 3;
}

template <size_t N>
static void everyKeyNamed(const faults::Bit (&table)[N], const char* which) {
  for (const auto& b : table)
    for (int lang = 0; lang <= 5; lang++) {
      const char* t = screentext::faultName(lang, b.key);
      char what[96]; std::snprintf(what, sizeof what, "%s: %s named in language %d", which, b.key, lang);
      check(t != nullptr && t[0], what);
      if (t) { std::snprintf(what, sizeof what, "%s: %s in language %d fits the fonts", which, b.key, lang); check(fontHolds(t), what); }
      if (t) { std::snprintf(what, sizeof what, "%s: \"%s\" fits the alert screen", which, t); check(fitsAlert(t), what); }
    }
}

int main() {
  // Errors.
  check(faults::firstError(0, false) == nullptr, "no error");
  check(same(faults::firstError(0x1, false), "no_pellets"), "2.26+: 0x1 no pellets");
  check(same(faults::firstError(0x8, false), "not_ignited"), "2.27: code 8 not ignited (issue #190)");
  check(same(faults::firstError(0x10 | 0x1, false), "lid_open"), "2.26+: the highest bit first");
  check(same(faults::firstError(0x10, true), "grate"), "2.25: 0x10 grate");
  check(same(faults::firstError(0x80000, false), "other"), "a bit no table names");
  // Warnings.
  check(faults::firstWarning(0, false, false, false) == nullptr, "no warning");
  check(same(faults::firstWarning(0x80 | 0x10 | 0x4, false, false, false), "flue_gas_flap"), "2.29: flue gas flap first");
  check(same(faults::firstWarning(0x80, false, true, false), "not_in_position"), "2.26/2.27: 0x80 not in position");
  check(same(faults::firstWarning(0x4, false, false, false), "door_open"), "door");
  check(same(faults::firstWarning(0x2, true, false, false), "lid_open"), "2.25: lid");
  check(same(faults::firstWarning(0x4, true, false, false), "other"), "2.25: an unknown bit");
  check(same(faults::firstWarning(0, false, false, true), "lid_open"), "the lid input without the warning");
  check(same(faults::firstWarning(0x4, false, false, true), "door_open"), "a named warning before the lid input");
  // Words.
  everyKeyNamed(faults::ERRORS, "errors");
  everyKeyNamed(faults::ERRORS_225, "errors 2.25");
  everyKeyNamed(faults::WARNINGS, "warnings");
  everyKeyNamed(faults::WARNINGS_225, "warnings 2.25");
  for (int lang = 0; lang <= 5; lang++) {
    char what[64]; std::snprintf(what, sizeof what, "not_in_position named in language %d", lang);
    check(screentext::faultName(lang, "not_in_position") != nullptr, what);
  }
  check(screentext::faultName(2, "other") == nullptr, "other has no name: the screen shows the code");
  std::printf("stove faults: %d failures\n", failures);
  return failures ? 1 : 0;
}
