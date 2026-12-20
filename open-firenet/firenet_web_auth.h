// Password of the page and the API (issue #183): HTTP Digest authentication (RFC 7616, MD5, qop=auth), so that the
// password itself never crosses the network, which matters as long as the bridge speaks plain HTTP.
//
// The web server of the Arduino core has a Digest check of its own, but it keeps a single nonce for the whole
// server: each new challenge cancels the nonce of every other client, and Home Assistant polling every few seconds
// would keep logging the owner's browser out (and the other way round). Here the nonce carries its own proof: the
// time it was made and a keyed hash of that time, with a key drawn at each start. Any nonce the bridge made in the
// last NONCE_TTL seconds is good for any client; an older one is answered "stale", and browsers and Home Assistant
// then retry with a new one without asking the owner again. The nonce counter is not checked: a request captured on
// the network can be replayed until its nonce ages out, which plain HTTP cannot prevent anyway.
//
// Only HA1 = MD5("admin:Open Firenet:<password>") is stored, never the password. After repeated wrong passwords from
// one address, that address is refused for a while (Throttle).
//
// No Arduino dependency: also built by test/web_auth_test.cpp.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace firenet {
namespace webauth {

static constexpr const char* USER = "admin";
static constexpr const char* REALM = "Open Firenet";
static constexpr uint32_t NONCE_TTL = 600;           // seconds

// ---- MD5 (RFC 1321) ------------------------------------------------------------------------------------------------
inline std::string md5Hex(const std::string& msg) {
  static const uint32_t K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
  static const uint8_t R[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20,
                                5, 9, 14, 20, 5, 9, 14, 20, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
  uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
  std::string m = msg;
  uint64_t bits = (uint64_t)msg.size() * 8;
  m += (char)0x80;
  while (m.size() % 64 != 56) m += (char)0;
  for (int i = 0; i < 8; i++) m += (char)((bits >> (8 * i)) & 0xff);
  for (size_t off = 0; off < m.size(); off += 64) {
    uint32_t w[16];
    for (int i = 0; i < 16; i++) {
      const unsigned char* p = (const unsigned char*)m.data() + off + 4 * i;
      w[i] = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    for (int i = 0; i < 64; i++) {
      uint32_t f; int g;
      if (i < 16) { f = (b & c) | (~b & d); g = i; }
      else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
      else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
      else { f = c ^ (b | ~d); g = (7 * i) % 16; }
      uint32_t t = d; d = c; c = b;
      uint32_t x = a + f + K[i] + w[g];
      b = b + ((x << R[i]) | (x >> (32 - R[i])));
      a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
  }
  char out[33];
  for (int i = 0; i < 16; i++) std::snprintf(out + 2 * i, 3, "%02x", (h[i / 4] >> (8 * (i % 4))) & 0xff);
  return std::string(out, 32);
}

// What is stored for a password.
inline std::string ha1(const std::string& password) { return md5Hex(std::string(USER) + ":" + REALM + ":" + password); }

inline bool isHa1(const std::string& s) {
  if (s.size() != 32) return false;
  for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

// Comparison whose time does not depend on where the texts differ.
inline bool sameText(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  unsigned char d = 0;
  for (size_t i = 0; i < a.size(); i++) d |= (unsigned char)(a[i] ^ b[i]);
  return d == 0;
}

// ---- nonces --------------------------------------------------------------------------------------------------------
// nonce = 8 hex digits of the time it was made (seconds since start) + MD5(key:time).
struct Nonces {
  std::string key;                                    // drawn at each start: the nonces of a previous start are refused

  std::string make(uint32_t now) const {
    char t[9]; std::snprintf(t, sizeof t, "%08x", (unsigned)now);
    return std::string(t) + md5Hex(key + ":" + t);
  }
  std::string opaque() const { return md5Hex("opaque:" + key); }
  enum Check { GOOD, STALE, BAD };
  Check check(const std::string& nonce, uint32_t now) const {
    if (nonce.size() != 40) return BAD;
    std::string t = nonce.substr(0, 8);
    for (char c : t) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return BAD;
    if (!sameText(nonce.substr(8), md5Hex(key + ":" + t))) return BAD;
    uint32_t made = (uint32_t)std::strtoul(t.c_str(), nullptr, 16);
    if (made > now || now - made > NONCE_TTL) return STALE;
    return GOOD;
  }
};

// ---- the Authorization header ----------------------------------------------------------------------------------------
// The value of `name` in a Digest header: quoted ("...", with \" escapes) or bare (up to the next comma).
inline std::string param(const std::string& header, const std::string& name) {
  size_t i = 0;
  while (i < header.size()) {
    while (i < header.size() && (header[i] == ' ' || header[i] == ',' || header[i] == '\t')) i++;
    size_t eq = header.find('=', i);
    if (eq == std::string::npos) return "";
    std::string key = header.substr(i, eq - i);
    while (!key.empty() && key.back() == ' ') key.pop_back();
    for (char& c : key) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    size_t v = eq + 1;
    while (v < header.size() && header[v] == ' ') v++;
    std::string value;
    if (v < header.size() && header[v] == '"') {
      v++;
      while (v < header.size() && header[v] != '"') {
        if (header[v] == '\\' && v + 1 < header.size()) v++;
        value += header[v++];
      }
      i = v + 1;
    } else {
      size_t e = header.find(',', v);
      value = header.substr(v, e == std::string::npos ? std::string::npos : e - v);
      while (!value.empty() && value.back() == ' ') value.pop_back();
      i = e == std::string::npos ? header.size() : e;
    }
    if (key == name) return value;
  }
  return "";
}

enum Result {
  MISSING,   // no Digest header: ask for the password
  GRANTED,
  STALE,     // right password, nonce too old or from before a restart: ask again with stale=true
  WRONG,     // wrong user or password: counts against the address
  INVALID,   // malformed, or for another address or realm: ask again
};

// Checks an Authorization header against the stored HA1. `path` is the request's path, without its query.
inline Result verify(const std::string& authorization, const std::string& method, const std::string& path,
                     const std::string& storedHa1, const Nonces& nonces, uint32_t now) {
  if (authorization.size() < 7 || authorization.compare(0, 7, "Digest ") != 0) return MISSING;
  std::string h = authorization.substr(7);
  std::string user = param(h, "username"), realm = param(h, "realm"), nonce = param(h, "nonce"), uri = param(h, "uri");
  std::string response = param(h, "response"), qop = param(h, "qop"), nc = param(h, "nc"), cnonce = param(h, "cnonce");
  std::string algorithm = param(h, "algorithm");
  if (user.empty() || nonce.empty() || uri.empty() || response.empty()) return INVALID;
  if (realm != REALM || (!algorithm.empty() && algorithm != "MD5")) return INVALID;
  std::string uriPath = uri.substr(0, uri.find('?'));
  size_t scheme = uriPath.find("://");                // absolute form ("http://host/path")
  if (scheme != std::string::npos) { size_t s = uriPath.find('/', scheme + 3); uriPath = s == std::string::npos ? "/" : uriPath.substr(s); }
  if (uriPath != path) return INVALID;
  if (!qop.empty() && (qop != "auth" || nc.empty() || cnonce.empty())) return INVALID;
  Nonces::Check n = nonces.check(nonce, now);
  if (n == Nonces::BAD) return INVALID;
  std::string ha2 = md5Hex(method + ":" + uri);
  std::string expected = qop.empty() ? md5Hex(storedHa1 + ":" + nonce + ":" + ha2)
                                     : md5Hex(storedHa1 + ":" + nonce + ":" + nc + ":" + cnonce + ":" + qop + ":" + ha2);
  std::string got = response;
  for (char& c : got) if (c >= 'A' && c <= 'F') c = (char)(c - 'A' + 'a');
  if (user != USER || !sameText(got, expected)) return WRONG;
  return n == Nonces::STALE ? STALE : GRANTED;
}

// The WWW-Authenticate header of a 401.
inline std::string challenge(const Nonces& nonces, uint32_t now, bool stale) {
  return std::string("Digest realm=\"") + REALM + "\", qop=\"auth\", algorithm=MD5, nonce=\"" + nonces.make(now) +
         "\", opaque=\"" + nonces.opaque() + "\"" + (stale ? ", stale=true" : "");
}

// ---- which paths ---------------------------------------------------------------------------------------------------
// Everything that shows or changes something. Open: /api/version (no data; lets the installer and Home Assistant find
// the bridge and see that it asks for a password) and the captive-portal answers of the setup hotspot.
inline bool protectedPath(const std::string& path) {
  if (path == "/api/version") return false;
  return path == "/" || path.compare(0, 5, "/api/") == 0 || path == "/log";
}

// ---- wrong passwords -----------------------------------------------------------------------------------------------
// After MAX_FAILS wrong passwords in a row from one address, that address is refused for LOCK_FIRST seconds, then
// twice as long at each new series, up to LOCK_MAX. A right password clears its record. Few addresses are kept: a
// new one takes the place of the oldest.
struct Throttle {
  static constexpr int SLOTS = 8, MAX_FAILS = 5;
  static constexpr uint32_t LOCK_FIRST = 30, LOCK_MAX = 900;
  struct Slot { uint32_t ip = 0; uint8_t fails = 0; uint8_t locks = 0; uint32_t until = 0; uint32_t seen = 0; };
  Slot slots[SLOTS];

  Slot* find(uint32_t ip) { for (auto& s : slots) if (s.ip == ip && (s.fails || s.locks || s.until)) return &s; return nullptr; }
  // Seconds left before this address may try again; 0 when it may.
  uint32_t lockedFor(uint32_t ip, uint32_t now) {
    Slot* s = find(ip);
    // A lock never lasts more than LOCK_MAX: a longer wait means the clock went back, and the lock is over.
    return s && s->until > now && s->until - now <= LOCK_MAX ? s->until - now : 0;
  }
  void failed(uint32_t ip, uint32_t now) {
    Slot* s = find(ip);
    if (!s) {
      s = &slots[0];
      for (auto& c : slots) if (!(c.fails || c.locks || c.until)) { s = &c; break; } else if (c.seen < s->seen) s = &c;
      *s = Slot(); s->ip = ip;
    }
    s->seen = now;
    if (++s->fails >= MAX_FAILS) {
      uint32_t lock = LOCK_FIRST;
      for (int i = 0; i < s->locks && lock < LOCK_MAX; i++) lock *= 2;
      if (lock > LOCK_MAX) lock = LOCK_MAX;
      s->until = now + lock; s->fails = 0; if (s->locks < 10) s->locks++;
    }
  }
  void granted(uint32_t ip) { if (Slot* s = find(ip)) *s = Slot(); }
};

}  // namespace webauth
}  // namespace firenet
