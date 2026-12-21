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
  const std::string nonce = "0000012c0000000037f92ab7c1992b3642d8b70bac5f4f08";
  check(n.make(300) == nonce, "nonce made at 300 s");
  check(n.make(300) == "0000012c0000000168a3af8e6b4f59b9bb71a0400989952a", "each challenge has its own nonce");
  check(n.check(nonce, 300) == Nonces::GOOD, "fresh nonce");
  check(n.check(nonce, 300 + NONCE_TTL) == Nonces::GOOD, "nonce at the end of its life");
  check(n.check(nonce, 301 + NONCE_TTL) == Nonces::STALE, "old nonce");
  check(n.check(nonce, 299) == Nonces::STALE, "nonce from the future (made before a restart)");
  Nonces other; other.key = "another start";
  check(other.check(nonce, 300) == Nonces::BAD, "nonce of another start");
  check(n.check("0000012d0000000037f92ab7c1992b3642d8b70bac5f4f08", 301) == Nonces::BAD, "nonce with a changed time");
  check(n.check("0000012c0000000137f92ab7c1992b3642d8b70bac5f4f08", 301) == Nonces::BAD, "nonce with a changed serial");
  check(n.check("short", 300) == Nonces::BAD, "malformed nonce");

  // Digest check, each with a fresh replay table.
  const std::string h1 = ha1("s3cret");
  auto v = [](const std::string& hd, const char* method, const char* path, const std::string& stored, const Nonces& ns, uint32_t now) {
    Replays fresh; return verify(hd, method, path, stored, ns, fresh, now);
  };
  check(v("", "GET", "/api/state", h1, n, 300) == MISSING, "no header");
  check(v("Basic YWRtaW46czNjcmV0", "GET", "/api/state", h1, n, 300) == MISSING, "Basic is not accepted");
  std::string good = header(nonce, "/api/state?x=1", "00000001", "abcdef", "c2b5de706311665bfdd97229b6615528");
  check(v(good, "GET", "/api/state", h1, n, 310) == GRANTED, "right password");
  check(v(header(nonce, "/api/state?x=1", "00000001", "abcdef", "C2B5DE706311665BFDD97229B6615528"), "GET", "/api/state", h1, n, 310) == GRANTED, "response in capitals");
  check(v(good, "GET", "/api/state", ha1("other"), n, 310) == WRONG, "wrong password");
  check(v(header(nonce, "/api/state?x=1", "00000001", "abcdef", "c2b5de706311665bfdd97229b6615528", "root"), "GET", "/api/state", h1, n, 310) == WRONG, "wrong user");
  check(v(good, "POST", "/api/state", h1, n, 310) == WRONG, "the response is bound to the method");
  check(v(good, "GET", "/api/controls", h1, n, 310) == INVALID, "the response is for another address");
  check(v(good, "GET", "/api/state", h1, n, 1000) == STALE, "right password, old nonce");
  check(v(good, "GET", "/api/state", h1, other, 310) == INVALID, "nonce of another start");
  check(v(header(nonce, "/api/state?x=1", "00000001", "abcdef", "c2b5de706311665bfdd97229b6615528", "admin", "Other"), "GET", "/api/state", h1, n, 310) == INVALID, "other realm");
  check(v(header(nonce, "/api/controls", "00000002", "xyz", "ca484f4c4c376c2a768eb97a4c4362f1"), "POST", "/api/controls", h1, n, 310) == GRANTED, "POST");
  check(v(header(nonce, "http://open-firenet.local/api/controls", "00000003", "xyz", "50194968f643aa959415ec578f58a3b2"), "POST", "/api/controls", h1, n, 310) == WRONG,
        "absolute uri: compared by path, hashed as sent");
  std::string rfc2069 = "Digest username=\"admin\", realm=\"Open Firenet\", nonce=\"" + nonce + "\", uri=\"/\", response=\"6c46f44da0b8a6865dfb35b19d313a7b\"";
  check(v(rfc2069, "GET", "/", h1, n, 310) == INVALID, "without qop (RFC 2069): refused, it has no counter");
  check(v(header(nonce, "/api/state?x=1", "1", "abcdef", "c2b5de706311665bfdd97229b6615528"), "GET", "/api/state", h1, n, 310) == INVALID, "nc not 8 hex digits");
  check(v("Digest username=\"admin\", realm=\"Open Firenet\"", "GET", "/", h1, n, 310) == INVALID, "incomplete header");
  check(param("a=\"x\\\"y\", b=2 , c=\"3\"", "b") == "2" && param("a=\"x\\\"y\", b=2 , c=\"3\"", "a") == "x\"y", "header parameters");

  // Replays: each nonce counter is accepted once.
  auto req = [&](const std::string& non, uint32_t count) {
    char nc[9]; std::snprintf(nc, sizeof nc, "%08x", (unsigned)count);
    std::string resp = md5Hex(h1 + ":" + non + ":" + nc + ":c:auth:" + md5Hex("GET:/api/state"));
    return header(non, "/api/state", nc, "c", resp);
  };
  {
    Replays rp;
    check(verify(good, "GET", "/api/state", h1, n, rp, 310) == GRANTED, "first use of a counter");
    check(verify(good, "GET", "/api/state", h1, n, rp, 311) == STALE, "the same request again is refused");
    check(verify(req(nonce, 3), "GET", "/api/state", h1, n, rp, 311) == GRANTED, "next counter");
    check(verify(req(nonce, 2), "GET", "/api/state", h1, n, rp, 311) == GRANTED, "a counter arriving late");
    check(verify(req(nonce, 2), "GET", "/api/state", h1, n, rp, 311) == STALE, "a late counter only once");
    check(verify(req(nonce, 3 + Replays::WINDOW), "GET", "/api/state", h1, n, rp, 312) == GRANTED, "a jump ahead");
    check(verify(req(nonce, 3), "GET", "/api/state", h1, n, rp, 312) == STALE, "below the window: refused");
    check(verify(req(n.make(320), Replays::WINDOW + 1), "GET", "/api/state", h1, n, rp, 320) == STALE, "a new nonce starts low");
    // Fill the table with other nonces: the first one, used least recently, is forgotten and can no longer be replayed.
    for (int i = 0; i < Replays::SLOTS; i++) check(verify(req(n.make(400 + i), 1), "GET", "/api/state", h1, n, rp, 400 + i) == GRANTED, "other client");
    check(verify(good, "GET", "/api/state", h1, n, rp, 500) == STALE, "a forgotten nonce is refused");
    Nonces again = n; again.serial = 1;                // a nonce made at 300 that the table never saw
    check(verify(req(again.make(300), 1), "GET", "/api/state", h1, n, rp, 500) == STALE, "an unseen nonce older than a forgotten one is refused");
    check(verify(req(n.make(500), 1), "GET", "/api/state", h1, n, rp, 500) == GRANTED, "a new nonce works");
  }

  // Challenge.
  Nonces cn; cn.key = "testkey";
  std::string c = challenge(cn, 300, true);
  check(c.find("nonce=\"" + nonce + "\"") != std::string::npos && c.find("stale=true") != std::string::npos &&
        c.find("qop=\"auth\"") != std::string::npos && c.find("realm=\"Open Firenet\"") != std::string::npos, "challenge");
  check(challenge(cn, 300, false).find("stale") == std::string::npos, "challenge without stale");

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
