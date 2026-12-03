#include "web_ui.h"

#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>

#include "artnet.h"
#include "config.h"
#include "dmx_io.h"
#include "leds.h"
#include "web_pages.h"
#include "wifi_manager.h"

static WebServer server(80);
static uint32_t rebootAtMs = 0;  // 0 = no reboot scheduled

static void scheduleReboot(uint32_t delayMs) { rebootAtMs = millis() + delayMs; }

// ------------------------------------------------------------------ helpers
static String jsonEscape(const String &s) {
  String o;
  o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      default:
        if ((uint8_t)c < 0x20) {
          char b[8];
          snprintf(b, sizeof(b), "\\u%04x", c);
          o += b;
        } else {
          o += c;
        }
    }
  }
  return o;
}

static String htmlEscape(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '&') o += "&amp;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

static void sendPage(const char *body) {
  String page;
  page.reserve(strlen(PAGE_HEAD) + strlen(body) + strlen(PAGE_FOOT));
  page += PAGE_HEAD;
  page += body;
  page += PAGE_FOOT;
  server.send(200, "text/html", page);
}

static void sendMessage(int code, const String &title, const String &text, const String &extraHead = "") {
  String page = PAGE_HEAD;
  page += "<div class=\"card\"><h2>" + htmlEscape(title) + "</h2><p>" + text + "</p></div>" + extraHead;
  page += PAGE_FOOT;
  server.send(code, "text/html", page);
}

static String ipStr(const IPAddress &ip) { return ip.toString(); }

static String universeStr(const ArtnetAddress &a) {
  char b[48];
  snprintf(b, sizeof(b), "%u.%u.%u (%u)", a.net, a.subnet, a.universe, a.portAddress());
  return b;
}

// ------------------------------------------------------------------ API
static void handleStatus() {
  uint32_t now = millis();
  bool sta = wifiStaConnected();
  WifiLedState ws = wifiLedState();
  const char *wifiStr = ws == WIFI_STATE_CONNECTED ? "connected" : ws == WIFI_STATE_AP ? "access point" : "connecting";

  const char *inState = "no signal";
  if (dmxStats.lastRxValidMs && now - dmxStats.lastRxValidMs < 1000) inState = "receiving";
  else if (dmxStats.lastRxErrorMs && now - dmxStats.lastRxErrorMs < 1000) inState = "errors";

  String j = "{";
  j += "\"hostname\":\"" + jsonEscape(config.hostname) + "\"";
  j += ",\"fw\":\"" FW_VERSION "\"";
  j += ",\"mode\":\"" + String(modeName(config.mode)) + "\"";
  j += ",\"uptime\":" + String(now / 1000);
  j += ",\"heap\":" + String(ESP.getFreeHeap());
  j += ",\"wifi\":\"" + String(wifiStr) + "\"";
  j += ",\"sta\":" + String(sta ? "true" : "false");
  j += ",\"ssid\":\"" + jsonEscape(config.ssid) + "\"";
  j += ",\"ip\":\"" + (sta ? ipStr(WiFi.localIP()) : String("")) + "\"";
  j += ",\"rssi\":" + String(sta ? WiFi.RSSI() : 0);
  j += ",\"apActive\":" + String(wifiApActive() ? "true" : "false");
  j += ",\"apSsid\":\"" + jsonEscape(config.apSsid) + "\"";
  j += ",\"apIp\":\"" + ipStr(WiFi.softAPIP()) + "\"";
  j += ",\"apClients\":" + String(wifiApActive() ? WiFi.softAPgetStationNum() : 0);
  j += ",\"dmxOut\":" + String(modeHasDmxOut(config.mode) ? "true" : "false");
  j += ",\"dmxIn\":" + String(modeHasDmxIn(config.mode) ? "true" : "false");
  j += ",\"outState\":\"" + String(dmxOutStateName(dmxOutState())) + "\"";
  j += ",\"inUniverse\":\"" + universeStr(config.inUniverse) + "\"";
  j += ",\"outUniverse\":\"" + universeStr(config.outUniverse) + "\"";
  j += ",\"dest\":\"" + (config.broadcast ? String("broadcast ") + ipStr(wifiBroadcastIp()) : ipStr(config.destIp)) + "\"";
  j += ",\"loss\":\"" + String(lossModeName(config.lossMode));
  if (config.lossMode != LOSS_HOLD) j += " after " + String(config.lossTimeoutMs) + " ms";
  j += "\"";
  j += ",\"inState\":\"" + String(inState) + "\"";
  j += ",\"artRx\":" + String(artnetStats.rxDmx);
  j += ",\"artErr\":" + String(artnetStats.rxErrors);
  j += ",\"artTx\":" + String(artnetStats.txDmx);
  j += ",\"dmxTx\":" + String(dmxStats.txFrames);
  j += ",\"dmxRx\":" + String(dmxStats.rxFrames);
  j += ",\"dmxErr\":" + String(dmxStats.rxErrors);
  j += "}";
  server.send(200, "application/json", j);
}

static void handleConfigJson() {
  const NodeConfig &c = config;
  String j = "{";
  j += "\"ssid\":\"" + jsonEscape(c.ssid) + "\"";
  j += ",\"hasPass\":" + String(c.pass.length() ? "true" : "false");
  j += ",\"host\":\"" + jsonEscape(c.hostname) + "\"";
  j += ",\"dhcp\":" + String(c.dhcp ? "true" : "false");
  j += ",\"ip\":\"" + ipStr(c.ip) + "\"";
  j += ",\"mask\":\"" + ipStr(c.mask) + "\"";
  j += ",\"gw\":\"" + ipStr(c.gw) + "\"";
  j += ",\"dns\":\"" + ipStr(c.dns) + "\"";
  j += ",\"apSsid\":\"" + jsonEscape(c.apSsid) + "\"";
  j += ",\"apHasPass\":" + String(c.apPass.length() ? "true" : "false");
  j += ",\"mode\":" + String(c.mode);
  j += ",\"inNet\":" + String(c.inUniverse.net);
  j += ",\"inSub\":" + String(c.inUniverse.subnet);
  j += ",\"inUni\":" + String(c.inUniverse.universe);
  j += ",\"outNet\":" + String(c.outUniverse.net);
  j += ",\"outSub\":" + String(c.outUniverse.subnet);
  j += ",\"outUni\":" + String(c.outUniverse.universe);
  j += ",\"bcast\":" + String(c.broadcast ? "true" : "false");
  j += ",\"destIp\":\"" + ipStr(c.destIp) + "\"";
  j += ",\"lossMode\":" + String(c.lossMode);
  j += ",\"lossTo\":" + String(c.lossTimeoutMs);
  j += "}";
  server.send(200, "application/json", j);
}

static void handleScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) {  // not started (or failed) -> start async scan
    WiFi.scanNetworks(true);
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  if (n == WIFI_SCAN_RUNNING) {
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  String j = "{\"networks\":[";
  bool first = true;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    // skip duplicates (same SSID on several APs), keep the first = strongest
    bool dup = false;
    for (int k = 0; k < i; k++) {
      if (WiFi.SSID(k) == ssid) { dup = true; break; }
    }
    if (dup) continue;
    if (!first) j += ",";
    first = false;
    j += "{\"ssid\":\"" + jsonEscape(ssid) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
         ",\"open\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  j += "]}";
  WiFi.scanDelete();
  server.send(200, "application/json", j);
}

// ------------------------------------------------------------------ settings POST
static bool argIp(const char *name, IPAddress &out) {
  IPAddress ip;
  if (!ip.fromString(server.arg(name))) return false;
  out = ip;
  return true;
}

static bool argInt(const char *name, long lo, long hi, long &out) {
  String s = server.arg(name);
  s.trim();
  if (!s.length()) return false;
  for (size_t i = 0; i < s.length(); i++) {
    if (!isDigit(s[i])) return false;
  }
  long v = s.toInt();
  if (v < lo || v > hi) return false;
  out = v;
  return true;
}

static String sanitizeHostname(const String &in) {
  String o;
  for (size_t i = 0; i < in.length() && o.length() < 32; i++) {
    char c = tolower(in[i]);
    if (isalnum(c) || c == '-') o += c;
  }
  return o;
}

static void handleSettingsPost() {
  NodeConfig c = config;
  String err;
  long v;

  // WiFi
  String ssid = server.arg("ssid");
  ssid.trim();
  if (ssid.length() > 32) err += "SSID too long.<br>";
  String pass = server.arg("pass");
  if (pass.length()) {
    if (pass.length() < 8 || pass.length() > 64) err += "WiFi password must be 8-64 characters.<br>";
    c.pass = pass;
  } else if (ssid != c.ssid) {
    c.pass = "";  // new network without password = open network
  }
  c.ssid = ssid;
  String host = sanitizeHostname(server.arg("host"));
  c.hostname = host.length() ? host : String("artnet-node");

  // IP
  c.dhcp = server.arg("dhcp") != "0";
  if (!c.dhcp) {
    if (!argIp("ip", c.ip)) err += "Invalid IP address.<br>";
    if (!argIp("mask", c.mask)) err += "Invalid subnet mask.<br>";
    if (!argIp("gw", c.gw)) err += "Invalid gateway.<br>";
    if (!argIp("dns", c.dns)) err += "Invalid DNS server.<br>";
  }

  // AP
  String apSsid = server.arg("apSsid");
  apSsid.trim();
  if (apSsid.length() < 1 || apSsid.length() > 32) err += "AP name must be 1-32 characters.<br>";
  else c.apSsid = apSsid;
  if (server.hasArg("apOpen")) {
    c.apPass = "";
  } else {
    String apPass = server.arg("apPass");
    if (apPass.length()) {
      if (apPass.length() < 8 || apPass.length() > 63) err += "AP password must be 8-63 characters.<br>";
      else c.apPass = apPass;
    } else if (!c.apPass.length()) {
      err += "Set an AP password or tick 'Open AP'.<br>";
    }
  }

  // Mode
  if (argInt("mode", 0, 2, v)) c.mode = (NodeMode)v;
  else err += "Invalid mode.<br>";

  // ArtNet in (only validated if the section is in use, otherwise kept)
  if (modeHasDmxOut(c.mode)) {
    if (argInt("inNet", 0, 127, v)) c.inUniverse.net = v; else err += "Invalid input Net.<br>";
    if (argInt("inSub", 0, 15, v)) c.inUniverse.subnet = v; else err += "Invalid input Sub-Net.<br>";
    if (argInt("inUni", 0, 15, v)) c.inUniverse.universe = v; else err += "Invalid input Universe.<br>";
    if (argInt("lossMode", 0, 2, v)) c.lossMode = (LossMode)v; else err += "Invalid signal-loss mode.<br>";
    if (c.lossMode != LOSS_HOLD) {
      if (argInt("lossTo", 100, 3600000, v)) c.lossTimeoutMs = v;
      else err += "Hold time must be 100-3600000 ms.<br>";
    }
  }
  if (modeHasDmxIn(c.mode)) {
    if (argInt("outNet", 0, 127, v)) c.outUniverse.net = v; else err += "Invalid output Net.<br>";
    if (argInt("outSub", 0, 15, v)) c.outUniverse.subnet = v; else err += "Invalid output Sub-Net.<br>";
    if (argInt("outUni", 0, 15, v)) c.outUniverse.universe = v; else err += "Invalid output Universe.<br>";
    c.broadcast = server.arg("bcast") != "0";
    if (!c.broadcast && !argIp("destIp", c.destIp)) err += "Invalid destination IP.<br>";
  }

  if (err.length()) {
    sendMessage(400, "Settings not saved", err + "<br><a href=\"javascript:history.back()\" style=\"color:#4fa3ff\">Back</a>");
    return;
  }

  config = c;
  configSave();
  String msg = "Settings stored. The node is rebooting now.<br><br>";
  if (c.ssid.length()) {
    msg += "It will join <b>" + htmlEscape(c.ssid) + "</b> and is then reachable at <b>http://" +
           htmlEscape(c.hostname) + ".local</b>";
    if (!c.dhcp) msg += " or <b>http://" + ipStr(c.ip) + "</b>";
    msg += ". If the network can't be reached, the access point <b>" + htmlEscape(c.apSsid) +
           "</b> opens again after about 15 seconds.";
  }
  sendMessage(200, "Saved", msg, "<script>setTimeout(()=>location.href='/',12000)</script>");
  scheduleReboot(1500);
}

// ------------------------------------------------------------------ OTA
static void handleUpdateUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    Serial.printf("[ota] start: %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.isRunning() && Update.write(up.buf, up.currentSize) != up.currentSize) {
      Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.end(true)) Serial.printf("[ota] success, %u bytes\n", up.totalSize);
    else Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    Serial.println("[ota] aborted");
  }
}

static void handleUpdateDone() {
  server.sendHeader("Connection", "close");
  if (Update.hasError() || !Update.isFinished()) {
    server.send(500, "text/plain", String("Update failed: ") + Update.errorString());
  } else {
    server.send(200, "text/plain", "Update successful. Rebooting...");
    scheduleReboot(1000);
  }
}

// ------------------------------------------------------------------ captive portal
static bool isCaptiveRequest() {
  if (!wifiApActive()) return false;
  String host = server.hostHeader();
  if (!host.length()) return false;
  if (host == ipStr(WiFi.softAPIP())) return false;
  if (wifiStaConnected() && host == ipStr(WiFi.localIP())) return false;
  if (host.equalsIgnoreCase(config.hostname) || host.equalsIgnoreCase(config.hostname + ".local")) return false;
  return true;
}

static void redirectToPortal() {
  server.sendHeader("Location", String("http://") + ipStr(WiFi.softAPIP()) + "/settings", true);
  server.send(302, "text/plain", "");
}

void webBegin() {
  server.on("/", HTTP_GET, [] {
    if (isCaptiveRequest()) return redirectToPortal();
    sendPage(PAGE_STATUS);
  });
  server.on("/settings", HTTP_GET, [] { sendPage(PAGE_SETTINGS); });
  server.on("/settings", HTTP_POST, handleSettingsPost);
  server.on("/update", HTTP_GET, [] { sendPage(PAGE_UPDATE); });
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/config", HTTP_GET, handleConfigJson);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/reboot", HTTP_POST, [] {
    sendMessage(200, "Rebooting", "The node restarts now.", "<script>setTimeout(()=>location.href='/',8000)</script>");
    scheduleReboot(1000);
  });
  server.on("/reset", HTTP_POST, [] {
    configFactoryReset();
    sendMessage(200, "Factory reset",
                "All settings erased. The node reboots and opens the access point <b>" +
                    htmlEscape(configDefaultApSsid()) + "</b>.");
    scheduleReboot(1500);
  });
  server.onNotFound([] {
    if (isCaptiveRequest()) return redirectToPortal();
    server.send(404, "text/plain", "Not found");
  });
  server.begin();
  Serial.println("[web] HTTP server on port 80");
}

void webLoop() {
  server.handleClient();
  if (rebootAtMs && (int32_t)(millis() - rebootAtMs) >= 0) {
    Serial.println("[sys] rebooting");
    ledsFlashAll(3);
    ESP.restart();
  }
}
