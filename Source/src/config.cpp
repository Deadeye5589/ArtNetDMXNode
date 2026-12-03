#include "config.h"

#include <Preferences.h>

NodeConfig config;

static const char *NVS_NS = "artnode";
static const uint8_t SCHEMA_VERSION = 1;

String configDefaultApSsid() {
  uint64_t mac = ESP.getEfuseMac();
  char name[24];
  snprintf(name, sizeof(name), "ArtNet-Node-%02X%02X", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  return name;
}

void configSetDefaults(NodeConfig &c) {
  c = NodeConfig();

  c.ssid = "";
  c.pass = "";
  c.hostname = "artnet-node";
  c.dhcp = true;
  c.ip = IPAddress(192, 168, 1, 100);
  c.mask = IPAddress(255, 255, 255, 0);
  c.gw = IPAddress(192, 168, 1, 1);
  c.dns = IPAddress(192, 168, 1, 1);
  c.apSsid = configDefaultApSsid();
  c.apPass = "artnet1234";
  c.mode = MODE_ARTNET_TO_DMX;
  c.inUniverse = ArtnetAddress();
  c.outUniverse = ArtnetAddress();
  c.outUniverse.universe = 1;
  c.broadcast = true;
  c.destIp = IPAddress(192, 168, 1, 255);
  c.lossMode = LOSS_HOLD;
  c.lossTimeoutMs = 3000;
}

static IPAddress getIp(Preferences &p, const char *key, IPAddress def) {
  return IPAddress(p.getUInt(key, (uint32_t)def));
}

void configLoad() {
  configSetDefaults(config);

  Preferences p;
  if (!p.begin(NVS_NS, true)) {
    Serial.println("[cfg] no stored settings, using defaults");
    return;
  }
  if (p.getUChar("ver", 0) != SCHEMA_VERSION) {
    Serial.println("[cfg] settings missing or schema mismatch, using defaults");
    p.end();
    return;
  }

  NodeConfig &c = config;
  c.ssid = p.getString("ssid", c.ssid);
  c.pass = p.getString("pass", c.pass);
  c.hostname = p.getString("host", c.hostname);
  c.dhcp = p.getBool("dhcp", c.dhcp);
  c.ip = getIp(p, "ip", c.ip);
  c.mask = getIp(p, "mask", c.mask);
  c.gw = getIp(p, "gw", c.gw);
  c.dns = getIp(p, "dns", c.dns);
  c.apSsid = p.getString("apSsid", c.apSsid);
  c.apPass = p.getString("apPass", c.apPass);
  c.mode = (NodeMode)p.getUChar("mode", c.mode);
  c.inUniverse.net = p.getUChar("inNet", c.inUniverse.net);
  c.inUniverse.subnet = p.getUChar("inSub", c.inUniverse.subnet);
  c.inUniverse.universe = p.getUChar("inUni", c.inUniverse.universe);
  c.outUniverse.net = p.getUChar("outNet", c.outUniverse.net);
  c.outUniverse.subnet = p.getUChar("outSub", c.outUniverse.subnet);
  c.outUniverse.universe = p.getUChar("outUni", c.outUniverse.universe);
  c.broadcast = p.getBool("bcast", c.broadcast);
  c.destIp = getIp(p, "destIp", c.destIp);
  c.lossMode = (LossMode)p.getUChar("lossMode", c.lossMode);
  c.lossTimeoutMs = p.getUInt("lossTo", c.lossTimeoutMs);
  p.end();

  if (c.mode > MODE_BIDIRECTIONAL) c.mode = MODE_ARTNET_TO_DMX;
  if (c.lossMode > LOSS_STOP) c.lossMode = LOSS_HOLD;
  Serial.println("[cfg] settings loaded");
}

void configSave() {
  Preferences p;
  if (!p.begin(NVS_NS, false)) {
    Serial.println("[cfg] ERROR: cannot open NVS for writing");
    return;
  }
  const NodeConfig &c = config;
  p.putString("ssid", c.ssid);
  p.putString("pass", c.pass);
  p.putString("host", c.hostname);
  p.putBool("dhcp", c.dhcp);
  p.putUInt("ip", (uint32_t)c.ip);
  p.putUInt("mask", (uint32_t)c.mask);
  p.putUInt("gw", (uint32_t)c.gw);
  p.putUInt("dns", (uint32_t)c.dns);
  p.putString("apSsid", c.apSsid);
  p.putString("apPass", c.apPass);
  p.putUChar("mode", c.mode);
  p.putUChar("inNet", c.inUniverse.net);
  p.putUChar("inSub", c.inUniverse.subnet);
  p.putUChar("inUni", c.inUniverse.universe);
  p.putUChar("outNet", c.outUniverse.net);
  p.putUChar("outSub", c.outUniverse.subnet);
  p.putUChar("outUni", c.outUniverse.universe);
  p.putBool("bcast", c.broadcast);
  p.putUInt("destIp", (uint32_t)c.destIp);
  p.putUChar("lossMode", c.lossMode);
  p.putUInt("lossTo", c.lossTimeoutMs);
  p.putUChar("ver", SCHEMA_VERSION);  // written last: marks a complete record
  p.end();
  Serial.println("[cfg] settings saved");
}

void configFactoryReset() {
  Preferences p;
  if (p.begin(NVS_NS, false)) {
    p.clear();
    p.end();
  }
  Serial.println("[cfg] factory reset done");
}

const char *modeName(NodeMode m) {
  switch (m) {
    case MODE_ARTNET_TO_DMX: return "ArtNet -> DMX";
    case MODE_DMX_TO_ARTNET: return "DMX -> ArtNet";
    case MODE_BIDIRECTIONAL: return "Bidirectional";
  }
  return "?";
}

const char *lossModeName(LossMode m) {
  switch (m) {
    case LOSS_HOLD: return "Hold last frame";
    case LOSS_HOLD_BLACKOUT: return "Hold, then blackout";
    case LOSS_STOP: return "Hold, then stop output";
  }
  return "?";
}
