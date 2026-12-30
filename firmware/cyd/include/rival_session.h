#pragma once
#include <stddef.h>
#include <stdint.h>

// Transport-independent policy. Authentication and nonce generation belong to
// the transport adapter. No packet can provision a peer or mutate a save.
namespace rival_session {
struct Frame {
  uint64_t id, echoNonce, senderNonce;
  uint32_t sequence, revision;
};

enum class Result : uint8_t { Rejected, Hello, Accepted };

template<size_t Capacity> class Table {
  static_assert(Capacity > 0, "A peer table needs at least one slot");
  struct Entry {
    uint64_t id = 0, localNonce = 0, remoteNonce = 0;
    uint32_t sequence = 0, revision = 0, touched = 0;
    bool active = false, established = false;
  };
  Entry entries[Capacity]{};

  Entry *find(uint64_t id) {
    if (!id) return nullptr;
    for (auto &e : entries) if (e.id == id) return &e;
    return nullptr;
  }
  const Entry *find(uint64_t id) const {
    if (!id) return nullptr;
    for (const auto &e : entries) if (e.id == id) return &e;
    return nullptr;
  }
  static bool expired(const Entry &e, uint32_t now) {
    return !e.active || uint32_t(now - e.touched) >= timeoutMs;
  }
  static void stop(Entry &e) {
    e.active = e.established = false;
    e.remoteNonce = 0;
    e.sequence = 0;
    // Keep the last local nonce and revision across reconnects.
  }
public:
  static constexpr uint32_t timeoutMs = 5000;

  // Only the trusted provisioning path may call this. No eviction on full.
  bool provision(uint64_t id) {
    if (!id) return false;
    if (find(id)) return true;
    for (auto &e : entries) if (!e.id) { e.id = id; return true; }
    return false;
  }
  bool revoke(uint64_t id) {
    Entry *e = find(id);
    if (!e) return false;
    *e = Entry{};
    return true;
  }
  // localNonce must be fresh, unpredictable and never reused, even after boot.
  bool begin(uint64_t id, uint64_t localNonce, uint32_t now) {
    Entry *e = find(id);
    if (!e || !localNonce || localNonce == e->localNonce) return false;
    stop(*e);
    e->localNonce = localNonce;
    e->touched = now;
    e->active = true;
    return true;
  }
  bool close(uint64_t id) {
    Entry *e = find(id);
    if (!e) return false;
    stop(*e);
    return true;
  }
  // Poll regularly to latch expiration before the millisecond clock wraps.
  void expire(uint32_t now) {
    for (auto &e : entries) if (expired(e, now)) stop(e);
  }
  bool live(uint64_t id, uint32_t now) const {
    const Entry *e = find(id);
    return e && e->established && !expired(*e, now);
  }
  uint64_t localNonce(uint64_t id) const {
    const Entry *e = find(id);
    return e && e->active ? e->localNonce : 0;
  }
  uint64_t remoteNonce(uint64_t id) const {
    const Entry *e = find(id);
    return e && e->established ? e->remoteNonce : 0;
  }
  // verifiedId is supplied only after authenticating the complete frame and
  // binding the transport key to a provisioned identity. Zero means unverified.
  Result accept(uint64_t verifiedId, const Frame &f, uint32_t now) {
    if (!verifiedId || verifiedId != f.id || !f.senderNonce || !f.sequence)
      return Result::Rejected;
    Entry *e = find(f.id);
    if (!e) return Result::Rejected;
    if (expired(*e, now)) { stop(*e); return Result::Rejected; }
    if (f.senderNonce == e->localNonce || f.revision < e->revision)
      return Result::Rejected;
    // A hello may be answered with a signed echo. It never changes state.
    if (!f.echoNonce) {
      if (e->established && f.senderNonce != e->remoteNonce) return Result::Rejected;
      return Result::Hello;
    }
    if (f.echoNonce != e->localNonce) return Result::Rejected;
    if (e->established && (f.senderNonce != e->remoteNonce || f.sequence <= e->sequence))
      return Result::Rejected;
    e->remoteNonce = f.senderNonce;
    e->sequence = f.sequence;
    e->revision = f.revision;
    e->touched = now;
    e->established = true;
    return Result::Accepted;
  }
};
}
