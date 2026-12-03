#include "wifi_manager.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include "netbios.h"
#include <WiFi.h>

#include "config.h"

// Timing, modelled on WLED's fallback-AP behaviour
static const uint32_t AP_FALLBACK_AFTER_MS = 15000;   // no STA link for this long -> open AP
static const uint32_t AP_CLOSE_AFTER_MS = 60000;      // STA up this long and AP unused -> close AP
static const uint32_t STA_RETRY_MS = 10000;           // reconnect interval without AP
static const uint32_t STA_RETRY_WITH_AP_MS = 30000;   // reconnect interval while AP is active

static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_MASK(255, 255, 255, 0);

static DNSServer dnsServer;
static bool apActive = false;
static bool forcedAp = false;
static bool staWasConnected = false;
static uint32_t staDownSinceMs = 0;
static uint32_t staUpSinceMs = 0;
static uint32_t lastStaAttemptMs = 0;

static bool haveSsid() { return config.ssid.length() > 0; }

static void startAp() {
  if (apActive) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK);
  bool ok;
  if (config.apPass.length() >= 8) {
    ok = WiFi.softAP(config.apSsid.c_str(), config.apPass.c_str());
  } else {
    ok = WiFi.softAP(config.apSsid.c_str());
  }
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(53, "*", AP_IP);
  apActive = true;
  Serial.printf("[wifi] AP '%s' %s, IP %s\n", config.apSsid.c_str(), ok ? "started" : "FAILED",
                WiFi.softAPIP().toString().c_str());
}

static void stopAp() {
  if (!apActive) return;
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apActive = false;
  Serial.println("[wifi] AP closed");
}

static void staBegin() {
  if (!haveSsid()) return;
  if (!config.dhcp) {
    WiFi.config(config.ip, config.gw, config.mask, config.dns);
  }
  WiFi.begin(config.ssid.c_str(), config.pass.c_str());
  lastStaAttemptMs = millis();
  Serial.printf("[wifi] connecting to '%s'\n", config.ssid.c_str());
}

void wifiBegin() {
  WiFi.persistent(false);  // settings live in our own NVS namespace
  WiFi.setAutoReconnect(false);
  WiFi.setHostname(config.hostname.c_str());
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // modem sleep adds large latency to ArtNet

  staDownSinceMs = millis();
  if (haveSsid()) {
    staBegin();
  } else {
    Serial.println("[wifi] no network configured");
    startAp();
  }

  if (MDNS.begin(config.hostname.c_str())) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[wifi] mDNS: http://%s.local\n", config.hostname.c_str());
  }

  // NetBIOS name so Windows tools / IP scanners show the hostname
  netbiosBegin(config.hostname);
}

void wifiLoop() {
  uint32_t now = millis();
  bool connected = WiFi.status() == WL_CONNECTED;

  if (connected && !staWasConnected) {
    staUpSinceMs = now;
    Serial.printf("[wifi] connected, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(),
                  WiFi.RSSI());
  } else if (!connected && staWasConnected) {
    staDownSinceMs = now;
    Serial.println("[wifi] connection lost");
  }
  staWasConnected = connected;

  if (connected) {
    if (apActive && !forcedAp && now - staUpSinceMs > AP_CLOSE_AFTER_MS &&
        WiFi.softAPgetStationNum() == 0) {
      stopAp();
    }
  } else {
    if (!apActive && (!haveSsid() || now - staDownSinceMs > AP_FALLBACK_AFTER_MS)) {
      startAp();
    }
    // Retry the configured network. While someone is connected to our AP we
    // don't scan, because channel hopping would drop their connection.
    uint32_t retry = apActive ? STA_RETRY_WITH_AP_MS : STA_RETRY_MS;
    if (haveSsid() && now - lastStaAttemptMs > retry &&
        (!apActive || WiFi.softAPgetStationNum() == 0)) {
      WiFi.disconnect();
      staBegin();
    }
  }

  if (apActive) dnsServer.processNextRequest();
  netbiosLoop();
}

void wifiForceAp() {
  forcedAp = true;
  Serial.println("[wifi] AP forced by button");
  startAp();
}

WifiLedState wifiLedState() {
  if (wifiStaConnected()) return WIFI_STATE_CONNECTED;
  if (apActive) return WIFI_STATE_AP;
  return WIFI_STATE_CONNECTING;
}

bool wifiStaConnected() { return WiFi.status() == WL_CONNECTED; }
bool wifiApActive() { return apActive; }
bool wifiNetworkUp() { return wifiStaConnected() || apActive; }

IPAddress wifiBroadcastIp() {
  if (wifiStaConnected()) {
    uint32_t ip = (uint32_t)WiFi.localIP();
    uint32_t mask = (uint32_t)WiFi.subnetMask();
    return IPAddress(ip | ~mask);
  }
  return IPAddress((uint32_t)AP_IP | ~(uint32_t)AP_MASK);
}

static bool inApSubnet(const IPAddress &ip) {
  return ((uint32_t)ip & (uint32_t)AP_MASK) == ((uint32_t)AP_IP & (uint32_t)AP_MASK);
}

IPAddress wifiLocalIpFor(const IPAddress &remote) {
  if (apActive && (inApSubnet(remote) || !wifiStaConnected())) return WiFi.softAPIP();
  return WiFi.localIP();
}

bool wifiIsOwnIp(const IPAddress &ip) {
  if (wifiStaConnected() && ip == WiFi.localIP()) return true;
  if (apActive && ip == WiFi.softAPIP()) return true;
  return false;
}
