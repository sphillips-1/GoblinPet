#pragma once
#include "../.pio/king_build.h"

// Read-only authenticated status. The OTA credential remains in its existing
// NVS namespace and is never sent over the network.
namespace kingManagement {
WiFiServer server(8750);
WiFiClient client;
uint8_t key[32], request[52];
size_t received = 0;
uint32_t acceptedAt = 0;
bool started = false;

bool mac(const uint8_t *data, size_t n, uint8_t *out) {
  return !mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                          key, sizeof key, data, n, out);
}
void close() {
  client.stop();
  received = 0;
}
void poll() {
  if (!WiFi.isConnected() || wifi.getConfigPortalActive()) {
    if (started) { close(); server.end(); started = false; }
    return;
  }
  if (!started) {
    Preferences prefs;
    if (!prefs.begin("cyd-ota", true)) return;
    String secret = prefs.getString("key");
    prefs.end();
    const char domain[] = "Goblin King management v1";
    if (!cydOta::validOtaKey(secret) ||
        mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                        reinterpret_cast<const uint8_t *>(secret.c_str()), secret.length(),
                        reinterpret_cast<const uint8_t *>(domain), sizeof(domain)-1, key)) return;
    server.begin();
    started = true;
  }
  if (!client || !client.connected()) {
    close();
    client = server.available();
    if (!client) return;
    acceptedAt = millis();
  }
  if (millis() - acceptedAt > 2000) { close(); return; }
  while (received < sizeof request && client.available()) {
    int c = client.read();
    if (c < 0) break;
    request[received++] = uint8_t(c);
  }
  if (received != sizeof request) return;
  uint8_t tag[32];
  if (memcmp(request, "KGM1", 4) || !mac(request, 20, tag) ||
      mbedtls_ct_memcmp(tag, request+20, sizeof tag)) { close(); return; }
  uint8_t response[384];
  memcpy(response, "KGR1", 4);
  memcpy(response+4, request+4, 16);
  String address = WiFi.macAddress();
  int n = snprintf(reinterpret_cast<char *>(response+22), sizeof(response)-54,
    "{\"marker\":\"Goblin-King-Game-v1\",\"seat\":3,\"mac\":\"%s\","
    "\"source\":\"%s\",\"saveOK\":%s,\"ota\":%s,\"uptimeMs\":%lu,\"phase\":%u}",
    address.c_str(), kingSourceSha, localCamp::otaSafe() ? "true" : "false",
    cydOta::otaActive && localCamp::otaSafe() ? "true" : "false",
    static_cast<unsigned long>(millis()), localCamp::releasePhase());
  if (n <= 0 || size_t(n) >= sizeof(response)-54) { close(); return; }
  response[20] = n & 255;
  response[21] = n >> 8;
  if (mac(response, 22+n, response+22+n)) client.write(response, 54+n);
  close();
}
}
