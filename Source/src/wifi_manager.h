#pragma once
#include <Arduino.h>
#include <IPAddress.h>

enum WifiLedState : uint8_t {
  WIFI_STATE_CONNECTING,  // trying to join the configured network, no AP yet
  WIFI_STATE_CONNECTED,   // joined the configured network
  WIFI_STATE_AP,          // configuration AP active, not joined
};

void wifiBegin();
void wifiLoop();
void wifiForceAp();  // open the configuration AP until reboot

WifiLedState wifiLedState();
bool wifiStaConnected();
bool wifiApActive();
bool wifiNetworkUp();  // STA connected or AP active

// Address used as ArtNet broadcast destination on the active network.
IPAddress wifiBroadcastIp();
// Our own IP on the interface that faces `remote`.
IPAddress wifiLocalIpFor(const IPAddress &remote);
bool wifiIsOwnIp(const IPAddress &ip);
