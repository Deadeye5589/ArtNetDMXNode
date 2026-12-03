#pragma once
#include <Arduino.h>
#include <IPAddress.h>

#define FW_VERSION "1.0.0"

enum NodeMode : uint8_t {
  MODE_ARTNET_TO_DMX = 0,  // ArtNet in  -> DMX out
  MODE_DMX_TO_ARTNET = 1,  // DMX in     -> ArtNet out
  MODE_BIDIRECTIONAL = 2,  // both at the same time
};

enum LossMode : uint8_t {
  LOSS_HOLD = 0,            // keep sending the last frame forever
  LOSS_HOLD_BLACKOUT = 1,   // hold, then send zeros after lossTimeoutMs
  LOSS_STOP = 2,            // hold, then stop DMX output after lossTimeoutMs
};

struct ArtnetAddress {
  uint8_t net = 0;       // 0..127
  uint8_t subnet = 0;    // 0..15
  uint8_t universe = 0;  // 0..15

  uint16_t portAddress() const {
    return ((uint16_t)(net & 0x7F) << 8) | ((subnet & 0x0F) << 4) | (universe & 0x0F);
  }
};

struct NodeConfig {
  // WiFi client
  String ssid;
  String pass;
  String hostname;

  // IP
  bool dhcp = true;
  IPAddress ip, mask, gw, dns;

  // Access point
  String apSsid;
  String apPass;

  // Function
  NodeMode mode = MODE_ARTNET_TO_DMX;
  ArtnetAddress inUniverse;   // ArtNet -> DMX out
  ArtnetAddress outUniverse;  // DMX in -> ArtNet
  bool broadcast = true;
  IPAddress destIp;

  // DMX output on ArtNet loss
  LossMode lossMode = LOSS_HOLD;
  uint32_t lossTimeoutMs = 3000;
};

extern NodeConfig config;

void configSetDefaults(NodeConfig &c);
void configLoad();
void configSave();
void configFactoryReset();  // erase NVS settings (does not reboot)
String configDefaultApSsid();  // "ArtNet-Node-XXXX" (from MAC)

const char *modeName(NodeMode m);
const char *lossModeName(LossMode m);
inline bool modeHasDmxOut(NodeMode m) { return m == MODE_ARTNET_TO_DMX || m == MODE_BIDIRECTIONAL; }
inline bool modeHasDmxIn(NodeMode m) { return m == MODE_DMX_TO_ARTNET || m == MODE_BIDIRECTIONAL; }
