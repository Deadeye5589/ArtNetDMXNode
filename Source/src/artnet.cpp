#include "artnet.h"

#include <WiFi.h>
#include <WiFiUdp.h>

#include "config.h"
#include "dmx_io.h"
#include "wifi_manager.h"

ArtnetStats artnetStats;

static const uint8_t ART_ID[8] = {'A', 'r', 't', '-', 'N', 'e', 't', 0};
static const uint16_t OP_POLL = 0x2000;
static const uint16_t OP_POLL_REPLY = 0x2100;
static const uint16_t OP_DMX = 0x5000;
static const uint8_t PROT_VER = 14;
static const uint16_t ART_DMX_HEADER = 18;
static const uint16_t ART_POLL_REPLY_LEN = 239;
static const uint32_t TX_MIN_INTERVAL_MS = 22;  // cap ArtNet output at ~44 Hz
static const uint8_t MAX_PACKETS_PER_LOOP = 8;

static WiFiUDP udp;
static uint8_t rxBuf[ART_DMX_HEADER + DMX_UNIVERSE_SIZE + 64];
static uint8_t txBuf[ART_DMX_HEADER + DMX_UNIVERSE_SIZE];
static uint8_t txSequence = 0;
static uint32_t lastTxMs = 0;
static uint32_t dmxInFrameNo = 0;
static uint8_t lastRxSequence = 0;

static void countError() {
  artnetStats.rxErrors++;
  artnetStats.lastRxErrorMs = millis();
}

// ---------------------------------------------------------------- ArtPollReply
static void sendPollReply(const IPAddress &to, uint8_t bindIndex, bool isOutputPort,
                          const ArtnetAddress &addr) {
  uint8_t r[ART_POLL_REPLY_LEN];
  memset(r, 0, sizeof(r));
  IPAddress ip = wifiLocalIpFor(to);
  uint8_t mac[6];
  WiFi.macAddress(mac);

  memcpy(r, ART_ID, 8);
  r[8] = OP_POLL_REPLY & 0xFF;
  r[9] = OP_POLL_REPLY >> 8;
  for (int i = 0; i < 4; i++) r[10 + i] = ip[i];
  r[14] = ARTNET_PORT & 0xFF;
  r[15] = ARTNET_PORT >> 8;
  r[16] = 1;  // firmware version hi
  r[17] = 0;  // firmware version lo
  r[18] = addr.net & 0x7F;
  r[19] = addr.subnet & 0x0F;
  r[20] = 0x00;  // OEM hi
  r[21] = 0xFF;  // OEM lo (unknown/generic)
  r[22] = 0;     // UBEA
  r[23] = 0xD0;  // Status1: indicators normal, port address set via front panel/web
  r[24] = 0;     // ESTA lo
  r[25] = 0;     // ESTA hi
  strncpy((char *)&r[26], config.hostname.c_str(), 17);
  snprintf((char *)&r[44], 64, "ArtNet-DMX Node %s (%s)", config.hostname.c_str(),
           isOutputPort ? "DMX out" : "DMX in");
  snprintf((char *)&r[108], 64, "#0001 [%04lu] OK", (unsigned long)(artnetStats.rxPolls % 10000));
  r[172] = 0;  // NumPorts hi
  r[173] = 1;  // NumPorts lo
  r[174] = isOutputPort ? 0x80 : 0x40;  // PortTypes[0]: DMX512, output from / input to ArtNet

  uint32_t now = millis();
  if (isOutputPort) {
    bool live = artnetStats.lastRxValidMs && now - artnetStats.lastRxValidMs < 3000;
    r[182] = live ? 0x80 : 0x00;  // GoodOutput: data being transmitted
    r[190] = addr.universe & 0x0F;  // SwOut[0]
  } else {
    bool live = dmxStats.lastRxValidMs && now - dmxStats.lastRxValidMs < 3000;
    r[178] = live ? 0x80 : 0x00;  // GoodInput: bit7 = data received
    r[186] = addr.universe & 0x0F;  // SwIn[0]
  }
  r[200] = 0x00;  // Style: StNode
  memcpy(&r[201], mac, 6);
  for (int i = 0; i < 4; i++) r[207 + i] = ip[i];  // BindIp
  r[211] = bindIndex;
  // Status2: web config | DHCP capable | 15-bit port address | DHCP in use
  r[212] = 0x01 | 0x04 | 0x08 | (config.dhcp ? 0x02 : 0x00);

  udp.beginPacket(to, ARTNET_PORT);
  udp.write(r, sizeof(r));
  udp.endPacket();
}

static void handlePoll(const IPAddress &from) {
  artnetStats.rxPolls++;
  uint8_t bind = 1;
  if (modeHasDmxOut(config.mode)) sendPollReply(from, bind++, true, config.inUniverse);
  if (modeHasDmxIn(config.mode)) sendPollReply(from, bind++, false, config.outUniverse);
}

// ---------------------------------------------------------------- ArtDmx in
static void handleDmx(const uint8_t *p, int len) {
  if (len < ART_DMX_HEADER) {
    countError();
    return;
  }
  uint16_t protVer = (p[10] << 8) | p[11];
  uint8_t seq = p[12];
  uint16_t portAddr = ((p[15] & 0x7F) << 8) | p[14];
  uint16_t dataLen = (p[16] << 8) | p[17];
  if (protVer < PROT_VER || dataLen < 1 || dataLen > DMX_UNIVERSE_SIZE ||
      ART_DMX_HEADER + dataLen > len) {
    countError();
    return;
  }
  if (!modeHasDmxOut(config.mode)) return;
  if (portAddr != config.inUniverse.portAddress()) return;  // not for us, not an error

  // Sequence check (0 = disabled). Small backwards steps are reordered packets;
  // large jumps are accepted (sender restart).
  if (seq != 0 && lastRxSequence != 0) {
    int8_t diff = (int8_t)(seq - lastRxSequence);
    if (diff < 0 && diff > -16) {
      countError();
      return;
    }
  }
  lastRxSequence = seq;

  dmxOutSetUniverse(p + ART_DMX_HEADER, dataLen);
  artnetStats.rxDmx++;
  artnetStats.lastRxValidMs = millis();
}

static void handlePacket(int len) {
  IPAddress from = udp.remoteIP();
  if (wifiIsOwnIp(from)) return;  // our own broadcast looping back

  if (len < 10 || memcmp(rxBuf, ART_ID, 8) != 0) {
    countError();
    return;
  }
  uint16_t op = rxBuf[8] | (rxBuf[9] << 8);
  switch (op) {
    case OP_DMX: handleDmx(rxBuf, len); break;
    case OP_POLL: handlePoll(from); break;
    default: break;  // other opcodes are not supported, silently ignored
  }
}

// ---------------------------------------------------------------- ArtDmx out
static void sendDmxIn() {
  uint32_t now = millis();
  if (now - lastTxMs < TX_MIN_INTERVAL_MS) return;
  if (!dmxInGetFrame(txBuf + ART_DMX_HEADER, &dmxInFrameNo)) return;

  const ArtnetAddress &a = config.outUniverse;
  memcpy(txBuf, ART_ID, 8);
  txBuf[8] = OP_DMX & 0xFF;
  txBuf[9] = OP_DMX >> 8;
  txBuf[10] = 0;
  txBuf[11] = PROT_VER;
  if (++txSequence == 0) txSequence = 1;
  txBuf[12] = txSequence;
  txBuf[13] = 0;  // physical port
  txBuf[14] = ((a.subnet & 0x0F) << 4) | (a.universe & 0x0F);
  txBuf[15] = a.net & 0x7F;
  txBuf[16] = DMX_UNIVERSE_SIZE >> 8;
  txBuf[17] = DMX_UNIVERSE_SIZE & 0xFF;

  IPAddress dest = config.broadcast ? wifiBroadcastIp() : config.destIp;
  udp.beginPacket(dest, ARTNET_PORT);
  udp.write(txBuf, sizeof(txBuf));
  if (udp.endPacket()) artnetStats.txDmx++;
  lastTxMs = now;
}

void artnetBegin() {
  udp.begin(ARTNET_PORT);
  Serial.printf("[artnet] listening on UDP %d, in universe %u, out universe %u\n", ARTNET_PORT,
                config.inUniverse.portAddress(), config.outUniverse.portAddress());
}

void artnetLoop() {
  if (!wifiNetworkUp()) return;

  for (uint8_t i = 0; i < MAX_PACKETS_PER_LOOP; i++) {
    int len = udp.parsePacket();
    if (len <= 0) break;
    if (len > (int)sizeof(rxBuf)) {
      udp.flush();
      countError();
      continue;
    }
    udp.read(rxBuf, len);
    handlePacket(len);
  }

  if (modeHasDmxIn(config.mode)) sendDmxIn();
}
