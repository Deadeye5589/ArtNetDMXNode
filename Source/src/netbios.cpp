#include "netbios.h"

#include <WiFi.h>
#include <WiFiUdp.h>

#include "wifi_manager.h"

static const uint16_t NBNS_PORT = 137;
static const uint16_t TYPE_NB = 0x0020;
static const uint16_t TYPE_NBSTAT = 0x0021;
static const uint8_t ENCODED_NAME_LEN = 32;
static const uint8_t QUESTION_LEN = 12 + 1 + ENCODED_NAME_LEN + 1 + 4;  // header + name + type/class

static WiFiUDP udp;
static char nbName[16];  // upper-case, max 15 chars, no padding
static bool started = false;

static void put16(uint8_t *p, uint16_t v) {
  p[0] = v >> 8;
  p[1] = v & 0xFF;
}
static uint16_t get16(const uint8_t *p) { return (p[0] << 8) | p[1]; }

// Decode a first-level encoded NetBIOS name: 32 chars 'A'..'P' -> 16 bytes.
static bool decodeName(const uint8_t *enc, uint8_t out[16]) {
  for (int i = 0; i < 16; i++) {
    uint8_t hi = enc[2 * i] - 'A';
    uint8_t lo = enc[2 * i + 1] - 'A';
    if (hi > 15 || lo > 15) return false;
    out[i] = (hi << 4) | lo;
  }
  return true;
}

// Does the decoded name (15 chars space padded + suffix) match our name?
static bool nameMatches(const uint8_t dec[16]) {
  uint8_t suffix = dec[15];
  if (suffix != 0x00 && suffix != 0x20) return false;  // workstation / server
  char name[16];
  memcpy(name, dec, 15);
  name[15] = 0;
  for (int i = 14; i >= 0 && name[i] == ' '; i--) name[i] = 0;
  return strcasecmp(name, nbName) == 0;
}

// Fixed 18-byte entry for the node status name table.
static void putNameEntry(uint8_t *p, const char *name, uint8_t suffix, uint16_t flags) {
  memset(p, ' ', 15);
  memcpy(p, name, strnlen(name, 15));
  p[15] = suffix;
  put16(p + 16, flags);
}

static void sendReply(const uint8_t *req, uint16_t type, const IPAddress &to, uint16_t port) {
  uint8_t r[QUESTION_LEN + 6 + 1 + 3 * 18 + 46];
  memset(r, 0, sizeof(r));
  size_t n = 0;

  put16(r, get16(req));                               // transaction id
  put16(r + 2, type == TYPE_NB ? 0x8500 : 0x8400);    // response, AA (+RD for NB)
  put16(r + 6, 1);                                    // answer count
  n = 12;
  memcpy(r + n, req + 12, 1 + ENCODED_NAME_LEN + 1);  // echo the queried name
  n += 1 + ENCODED_NAME_LEN + 1;
  put16(r + n, type);
  put16(r + n + 2, 0x0001);  // class IN
  n += 4;

  IPAddress ip = wifiLocalIpFor(to);
  if (type == TYPE_NB) {
    uint32_t ttl = 300;
    r[n++] = ttl >> 24; r[n++] = ttl >> 16; r[n++] = ttl >> 8; r[n++] = ttl;
    put16(r + n, 6);  n += 2;   // RDLENGTH
    put16(r + n, 0);  n += 2;   // NB_FLAGS: unique, B-node
    for (int i = 0; i < 4; i++) r[n++] = ip[i];
  } else {
    n += 4;  // TTL 0
    const uint8_t numNames = 3;
    uint16_t rdlen = 1 + numNames * 18 + 46;
    put16(r + n, rdlen);  n += 2;
    r[n++] = numNames;
    putNameEntry(r + n, nbName, 0x00, 0x0400);       n += 18;  // <00> unique, active
    putNameEntry(r + n, nbName, 0x20, 0x0400);       n += 18;  // <20> unique, active
    putNameEntry(r + n, "WORKGROUP", 0x00, 0x8400);  n += 18;  // <00> group, active
    WiFi.macAddress(r + n);  // unit ID; remaining statistics stay zero
    n += 46;
  }

  udp.beginPacket(to, port);
  udp.write(r, n);
  udp.endPacket();
}

void netbiosBegin(const String &hostname) {
  String n = hostname.substring(0, 15);
  n.toUpperCase();
  strlcpy(nbName, n.c_str(), sizeof(nbName));
  started = udp.begin(NBNS_PORT);
  Serial.printf("[netbios] name %s %s\n", nbName, started ? "active" : "FAILED");
}

void netbiosLoop() {
  if (!started || !wifiNetworkUp()) return;
  for (int i = 0; i < 4; i++) {
    int len = udp.parsePacket();
    if (len <= 0) return;
    uint8_t req[64];
    if (len < QUESTION_LEN || len > (int)sizeof(req)) {
      udp.flush();
      continue;
    }
    udp.read(req, len);

    uint16_t flags = get16(req + 2);
    if ((flags & 0x8000) || ((flags >> 11) & 0x0F) != 0) continue;  // only queries
    if (get16(req + 4) != 1) continue;                              // one question
    if (req[12] != ENCODED_NAME_LEN) continue;
    uint16_t qtype = get16(req + 12 + 1 + ENCODED_NAME_LEN + 1);

    uint8_t dec[16];
    if (!decodeName(req + 13, dec)) continue;

    if (qtype == TYPE_NB && nameMatches(dec)) {
      sendReply(req, TYPE_NB, udp.remoteIP(), udp.remotePort());
    } else if (qtype == TYPE_NBSTAT && (dec[0] == '*' || nameMatches(dec))) {
      sendReply(req, TYPE_NBSTAT, udp.remoteIP(), udp.remotePort());
    }
  }
}
