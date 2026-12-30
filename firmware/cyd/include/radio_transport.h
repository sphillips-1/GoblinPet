#pragma once
#include "radio_wire.h"

// Single owner of ESP-NOW's receive callback. Call the control and polling
// methods from the Arduino loop only. The Wi-Fi task only copies to queues.
namespace radio_transport {
static QueueHandle_t legacyInbox = nullptr, rivalInbox = nullptr;
static bool started = false, hasLegacyPeer = false;
static uint32_t radioGeneration = 0;
static uint8_t legacyPeer[radio_wire::macSize] = {};

inline void incoming(const uint8_t *mac, const uint8_t *data, int length) {
  if (length <= 0) return;
  const auto route = radio_wire::classify(mac, hasLegacyPeer ? legacyPeer : nullptr,
                                          data, size_t(length));
  if (route == radio_wire::Route::Legacy && legacyInbox) {
    // Preserve the original Nearby latest-packet behavior.
    xQueueOverwrite(legacyInbox, data);
  } else if (route == radio_wire::Route::Rival && rivalInbox) {
    radio_wire::Datagram packet;
    memcpy(packet.mac, mac, sizeof packet.mac);
    packet.size = uint16_t(length);
    memcpy(packet.data, data, size_t(length));
    // Never block the Wi-Fi task. A full queue drops the incoming datagram.
    xQueueSend(rivalInbox, &packet, 0);
  }
}

inline bool active() { return started; }
// Consumers must invalidate sessions when this changes, including after a
// Wi-Fi recovery or portal. They must also detect channel changes separately.
inline uint32_t generation() { return radioGeneration; }
inline void stop() {
  if (!started) return;
  esp_now_unregister_recv_cb();
  esp_now_deinit();
  started = false;
  ++radioGeneration;
  if (legacyInbox) xQueueReset(legacyInbox);
  if (rivalInbox) xQueueReset(rivalInbox);
}
// Legacy peer is fixed for the lifetime of the running radio. The MAC is
// used only for the old Nearby filter and never grants Rival trust.
inline bool begin(const uint8_t *legacy) {
  if (!legacy) return false;
  if (started) return hasLegacyPeer && !memcmp(legacyPeer, legacy, sizeof legacyPeer);
  if (!(int(WiFi.getMode()) & int(WIFI_STA))) return false;
  if (!legacyInbox) legacyInbox = xQueueCreate(1, radio_wire::legacySize);
  if (!rivalInbox) rivalInbox = xQueueCreate(4, sizeof(radio_wire::Datagram));
  if (!legacyInbox || !rivalInbox) return false;
  memcpy(legacyPeer, legacy, sizeof legacyPeer);
  hasLegacyPeer = true;
  if (esp_now_init() != ESP_OK) return false;
  if (esp_now_register_recv_cb(incoming) != ESP_OK) {
    esp_now_deinit();
    return false;
  }
  cydOta::beforeRadioRestart = stop;
  started = true;
  return true;
}
// Channel zero follows the current station channel. No channel changes or
// encryption keys are installed here. Caller controls peer admission.
inline bool addPeer(const uint8_t *mac) {
  if (!started || !mac) return false;
  if (esp_now_is_peer_exist(mac)) return true;
  esp_now_peer_info_t peer{};
  memcpy(peer.peer_addr, mac, sizeof peer.peer_addr);
  peer.ifidx = WIFI_IF_STA;
  peer.channel = 0;
  return esp_now_add_peer(&peer) == ESP_OK;
}
// Runtime consumers may release only their own peers. The legacy Nearby peer
// remains owned by this transport until stop().
inline void removePeer(const uint8_t *mac) {
  if (!started || !mac || (hasLegacyPeer && !memcmp(mac, legacyPeer, sizeof legacyPeer))) return;
  if (esp_now_is_peer_exist(mac)) esp_now_del_peer(mac);
}
inline bool send(const uint8_t *mac, const uint8_t *data, size_t size) {
  return started && mac && data && size && size <= radio_wire::maxPayload &&
         esp_now_send(mac, data, size) == ESP_OK;
}
inline bool pollLegacy(void *packet, size_t size) {
  return legacyInbox && packet && size == radio_wire::legacySize &&
         xQueueReceive(legacyInbox, packet, 0) == pdTRUE;
}
// The returned bytes are untrusted. Verify certificate/handshake or envelope
// before using them. MAC is a radio address, never an authenticated identity.
inline bool pollRival(radio_wire::Datagram &packet) {
  return rivalInbox && xQueueReceive(rivalInbox, &packet, 0) == pdTRUE;
}
} // namespace radio_transport
