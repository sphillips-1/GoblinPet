#pragma once
#include "game_identity_crypto.h"
#include <WiFi.h>
#include <nvs.h>
#include <esp_random.h>

namespace game_identity {
struct NvsStore {
  Read read(uint8_t *out, size_t size) {
    nvs_handle_t h;
    if (nvs_open("gv-identity", NVS_READWRITE, &h) != ESP_OK) return Read::Error;
    size_t n = 0;
    esp_err_t err = nvs_get_blob(h, "identity-v1", nullptr, &n);
    if (err == ESP_ERR_NVS_NOT_FOUND) { nvs_close(h); return Read::Missing; }
    if (err != ESP_OK || n != size) { nvs_close(h); return Read::Error; }
    err = nvs_get_blob(h, "identity-v1", out, &n);
    nvs_close(h);
    return err == ESP_OK && n == size ? Read::Present : Read::Error;
  }
  bool write(const uint8_t *data, size_t size) {
    nvs_handle_t h;
    if (nvs_open("gv-identity", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_blob(h, "identity-v1", data, size);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
  }
};
inline int hardwareRandom(void *, unsigned char *out, size_t n) {
  // ESP32-S3 has a true entropy source while the Wi-Fi radio is enabled.
  if (WiFi.getMode() == WIFI_OFF) return -1;
  esp_fill_random(out, n);
  return 0;
}
// Runtime interface. Private scalars are loaded only inside this facade and
// erased before returning. There is no private-key export operation.
class Device {
  uint8_t seat;
public:
  explicit Device(uint8_t s) : seat(s) {}
  bool certificate(uint8_t *out) const {
    NvsStore store; Crypto crypto(hardwareRandom); Identity i;
    bool ok = load(store, crypto, seat, i) == State::Ready;
    if (ok) memcpy(out, i.certificate, certSize);
    erase(&i, sizeof i); return ok;
  }
  bool signDigest(const uint8_t *digest, uint8_t *sig) const {
    NvsStore store; Crypto crypto(hardwareRandom); Identity i;
    bool ok = load(store, crypto, seat, i) == State::Ready && crypto.signDigest(i, digest, sig);
    erase(&i, sizeof i); return ok;
  }
  bool verifyPeerCertificate(const uint8_t *cert) const {
    NvsStore store; Crypto crypto(hardwareRandom); Identity i;
    bool ok = load(store, crypto, seat, i) == State::Ready && crypto.verifyCertificate(i.caPublic, cert);
    erase(&i, sizeof i); return ok;
  }
  bool ready() const {
    NvsStore store; Crypto crypto(hardwareRandom); Identity i;
    bool ok = load(store, crypto, seat, i) == State::Ready;
    erase(&i, sizeof i); return ok;
  }
};
class Ephemeral {
  Identity key;
  bool active = false;
public:
  Ephemeral() = default;
  Ephemeral(const Ephemeral &) = delete;
  Ephemeral &operator=(const Ephemeral &) = delete;
  ~Ephemeral() { clear(); }
  void clear() { erase(&key, sizeof key); active = false; }
  bool begin() {
    clear(); Crypto crypto(hardwareRandom);
    active = crypto.generate(key);
    if (!active) clear();
    return active;
  }
  bool publicKey(uint8_t *out) const {
    Crypto crypto(hardwareRandom); return active && crypto.publicKey(key, out);
  }
  bool sharedSecret(const uint8_t *peerPublic, uint8_t *out) const {
    Crypto crypto(hardwareRandom); return active && crypto.sharedSecret(key, peerPublic, out);
  }
};
}
