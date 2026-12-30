#pragma once
#include "rival_snapshot.h"

namespace rival_runtime_policy {
inline bool due(uint32_t now, uint32_t last, uint32_t interval) {
  return uint32_t(now-last) >= interval;
}
inline bool unicastSource(const uint8_t *mac) {
  if (!mac || (mac[0] & 1)) return false;
  uint8_t any=0;
  for (unsigned i=0;i<6;++i) any|=mac[i];
  return any!=0;
}
struct LinkGuard {
  bool active = false;
  uint32_t generation = 0;
  int channel = 0;
  bool changed(bool eligible, bool radio, uint32_t gen, int ch) const {
    return active && (!eligible || !radio || generation != gen || channel != ch);
  }
  void start(uint32_t gen, int ch) { active=true; generation=gen; channel=ch; }
  void clear() { active=false; generation=0; channel=0; }
};

// Only changed public projections consume a durable revision. The source
// revision is ignored. Failure leaves the previously published value intact.
class Projection {
  uint8_t previous[rival_snapshot::wireSize]{};
  uint64_t id = 0;
  uint32_t revision = 0;
public:
  template<class Allocator>
  bool update(const rival_snapshot::Snapshot &source, Allocator &allocator,
              rival_snapshot::Snapshot &out) {
    if (id && id != source.tribeId) return false;
    auto normalized = source;
    normalized.revision = 1;
    uint8_t bytes[rival_snapshot::wireSize];
    if (!rival_snapshot::encode(normalized, bytes, sizeof bytes)) return false;
    if (!revision || memcmp(previous, bytes, sizeof bytes)) {
      uint32_t next;
      if (!allocator.next(next) || !next) return false;
      memcpy(previous, bytes, sizeof bytes);
      id=source.tribeId; revision=next;
    }
    normalized.revision=revision; out=normalized; return true;
  }
};
}
