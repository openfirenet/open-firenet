// Password of the page and the API (firenet_web_auth.h, issue #183): MD5, nonces, the Digest check, the protected
// paths and the lock after wrong passwords. Expected values computed with Python's hashlib.
#include <cstdio>
#include <string>
#include "firenet_web_auth.h"

using namespace firenet::webauth;
static int failures = 0, checks = 0;
static void check(bool ok, const char* what) { checks++; if (!ok) { std::printf("ECHEC: %s\n", what); failures++; } }

static std::string header(const std::string& nonce, const std::string& uri, const std::string& nc, const std::string& cnonce,
                          const std::string& response, const std::string& user = "admin", const std::string& realm = "Open Firenet") {
  return "Digest username=\"" + user + "\", realm=\"" + realm + "\", nonce=\"" + nonce + "\", uri=\"" + uri +
         "\", algorithm=MD5, qop=auth, nc=" + nc + ", cnonce=\"" + cnonce + "\", response=\"" + response + "\", opaque=\"x\"";
}

int main() {
  // MD5.
  check(md5Hex("") == "d41d8cd98f00b204e9800998ecf8427e", "md5 of nothing");
  check(md5Hex("Mufasa:testrealm@host.com:Circle Of Life") == "939e7578ed9e3c518a452acee763bce9", "md5 of the RFC 2617 example");
  check(md5Hex(std::string(200, 'a')) == "887f30b43b2867f4a9accceee7d16e6c", "md5 over several blocks");
  check(ha1("s3cret") == "c88b705bdc845e4de3d8b340d4be8e83", "HA1 of a password");
  check(isHa1(ha1("x")) && !isHa1("") && !isHa1(std::string(32, 'g')), "what an HA1 looks like");

  // Nonces.
  Nonces n; n.key = "testkey";
  const std::string nonce = "0000012c84370e0866382746104dd4306cf3bbe3";
  check(n.make(300) == nonce, "nonce made at 300 s");
  check(n.check(nonce, 300) == Nonces::GOOD, "fresh nonce");
  check(n.check(nonce, 300 + NONCE_TTL) == Nonces::GOOD, "nonce at the end of its life");
  check(n.check(nonce, 301 + NONCE_TTL) == Nonces::STALE, "old nonce");
  check(n.check(nonce, 299) == Nonces::STALE, "nonce from the future (made before a restart)");
  Nonces other; other.key = "another start";
  check(other.check(nonce, 300) == Nonces::BAD, "nonce of another start");
  check(n.check("0000012d84370e0866382746104dd4306cf3bbe3", 301) == Nonces::BAD, "nonce with a changed time");
  check(n.check("short", 300) == Nonces::BAD, "malformed nonce");

  // Digest check.
  const std::string h1 = ha1("s3cret");
  check(verify("", "GET", "/api/state", h1, n, 300) == MISSING, "no header");
  check(verify("Basic YWRtaW46czNjcmV0", "GET", "/api/state", h1, n, 300) == MISSING, "Basic is not accepted");
  std::string good = header(nonce, "/api/state?x=1", "00000001", "abcdef", "8518f96a3a4e6343eea142a23ecc6147");
  check(verify(good, "GET", "/api/state", h1, n, 310) == GRANTED, "right password");
  check(verify(header(nonce, "/api/state?x=1", "00000001", "abcdef", "8518F96A3A4E6343EEA142A23ECC6147"), "GET", "/api/state", h1, n, 310) == GRANTED, "response in capitals");
  check(verify(good, "GET", "/api/state", ha1("other"), n, 310) == WRONG, "wrong password");
  check(verify(header(nonce, "/api/state?x=1", "00000001", "abcdef", "8518f96a3a4e6343eea142a23ecc6147", "root"), "GET", "/api/state", h1, n, 310) == WRONG, "wrong user");
  check(verify(good, "POST", "/api/state", h1, n, 310) == WRONG, "the response is bound to the method");
  check(verify(good, "GET", "/api/controls", h1, n, 310) == INVALID, "the response is for another address");
  check(verify(good, "GET", "/api/state", h1, n, 1000) == STALE, "right password, old nonce");
  check(verify(good, "GET", "/api/state", h1, other, 310) == INVALID, "nonce of another start");
  check(verify(header(nonce, "/api/state?x=1", "00000001", "abcdef", "8518f96a3a4e6343eea142a23ecc6147", "admin", "Other"), "GET", "/api/state", h1, n, 310) == INVALID, "other realm");
  check(verify(header(nonce, "/api/controls", "00000002", "xyz", "abc2d1c66cfb2dc55da124ddf47b243f"), "POST", "/api/controls", h1, n, 310) == GRANTED, "POST");
  check(verify(header(nonce, "http://open-firenet.local/api/controls", "00000002", "xyz", "abc2d1c66cfb2dc55da124ddf47b243f"), "POST", "/api/controls", h1, n, 310) == WRONG,
        "absolute uri: compared by path, hashed as sent");
  std::string rfc2069 = "Digest username=\"admin\", realm=\"Open Firenet\", nonce=\"" + nonce + "\", uri=\"/\", response=\"6c46f44da0b8a6865dfb35b19d313a7b\"";
  check(verify(rfc2069, "GET", "/", h1, n, 310) == GRANTED, "without qop (RFC 2069)");
  check(verify("Digest username=\"admin\", realm=\"Open Firenet\"", "GET", "/", h1, n, 310) == INVALID, "incomplete header");
  check(param("a=\"x\\\"y\", b=2 , c=\"3\"", "b") == "2" && param("a=\"x\\\"y\", b=2 , c=\"3\"", "a") == "x\"y", "header parameters");

  // Challenge.
  std::string c = challenge(n, 300, true);
  check(c.find("nonce=\"" + nonce + "\"") != std::string::npos && c.find("stale=true") != std::string::npos &&
        c.find("qop=\"auth\"") != std::string::npos && c.find("realm=\"Open Firenet\"") != std::string::npos, "challenge");
  check(challenge(n, 300, false).find("stale") == std::string::npos, "challenge without stale");

  // Paths.
  check(protectedPath("/") && protectedPath("/api/state") && protectedPath("/api/controls") && protectedPath("/log"), "protected paths");
  check(!protectedPath("/api/version") && !protectedPath("/generate_204") && !protectedPath("/hotspot-detect.html"), "open paths");

  // Wrong passwords.
  Throttle t;
  const uint32_t a = 0x0a00000a, b = 0x0a00000b;
  for (int i = 0; i < Throttle::MAX_FAILS - 1; i++) t.failed(a, 100);
  check(t.lockedFor(a, 100) == 0, "not locked before the limit");
  t.failed(a, 100);
  check(t.lockedFor(a, 100) == Throttle::LOCK_FIRST, "locked at the limit");
  check(t.lockedFor(b, 100) == 0, "another address is not locked");
  check(t.lockedFor(a, 100 + Throttle::LOCK_FIRST) == 0, "free again after the lock");
  for (int i = 0; i < Throttle::MAX_FAILS; i++) t.failed(a, 200);
  check(t.lockedFor(a, 200) == 2 * Throttle::LOCK_FIRST, "the next lock is twice as long");
  for (int k = 0; k < 10; k++) for (int i = 0; i < Throttle::MAX_FAILS; i++) t.failed(a, 300 + k);
  check(t.lockedFor(a, 310) <= Throttle::LOCK_MAX && t.lockedFor(a, 309) > 0, "the lock has a ceiling");
  t.granted(a);
  check(t.lockedFor(a, 310) == 0, "a right password clears the record");
  for (uint32_t ip = 1; ip <= 20; ip++) t.failed(ip, ip);   // more addresses than slots: no crash, the newest are kept
  for (int i = 0; i < Throttle::MAX_FAILS - 1; i++) t.failed(20, 21);
  check(t.lockedFor(20, 21) > 0, "a new address is still counted when the table is full");
  {
    Throttle w;   // a lock taken late, then the clock goes back to zero: the old lock must not come back
    for (int i = 0; i < Throttle::MAX_FAILS; i++) w.failed(a, 4000000);
    check(w.lockedFor(a, 4000000) == Throttle::LOCK_FIRST, "locked late in the clock");
    check(w.lockedFor(a, 5) == 0, "a clock gone back does not bring the lock back");
  }

  std::printf("web auth: %d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
