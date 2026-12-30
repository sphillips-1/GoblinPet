#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Routing only. Neither a magic value nor a source MAC authenticates a peer.
namespace radio_wire {
constexpr size_t maxPayload = 250, legacySize = 20, macSize = 6;
enum class Route : uint8_t { Drop, Legacy, Rival };

inline Route classify(const uint8_t *mac, const uint8_t *legacyPeer,
                      const uint8_t *data, size_t size) {
  if (!mac || !data || !size || size > maxPayload) return Route::Drop;
  if (size == legacySize && legacyPeer && !memcmp(mac, legacyPeer, macSize) &&
      data[16] == 1) return Route::Legacy;
  // Rival discovery, handshake and authenticated envelope. Full validation
  // and authentication are the consumer's responsibility.
  if (size >= 8 && (!memcmp(data, "GVAD", 4) || !memcmp(data, "GVHS", 4) ||
                    !memcmp(data, "GVAE", 4) || !memcmp(data, "GVLE", 4))) return Route::Rival;
  return Route::Drop;
}
struct Datagram {
  uint8_t mac[macSize] = {};
  uint16_t size = 0;
  uint8_t data[maxPayload] = {};
};
} // namespace radio_wire
