#pragma once
#include "rival_handshake.h"
#include "rival_live_wire.h"
#include <new>

namespace rival_discovery {
constexpr size_t advertisementSize = 8 + rival_handshake::certificateSize;
constexpr uint32_t retryMs = 750, verifyIntervalMs = 250;
constexpr uint32_t candidateLeaseMs = 3000;
static_assert(advertisementSize <= 250, "Advertisement exceeds radio payload");

// A radio address is a routing hint only. The signed certificate and mutual
// handshake establish identity. The adapter owns broadcast and unicast I/O.
struct Address { uint8_t bytes[6]; };
inline bool same(const Address &a, const Address &b) { return !memcmp(a.bytes, b.bytes, 6); }
using Send = bool (*)(void *, const Address &, const uint8_t *, size_t);

inline bool advertisement(const uint8_t *cert, uint8_t *out, size_t capacity) {
  if (!cert || !out || capacity < advertisementSize || memcmp(cert, "GVC1", 4)) return false;
  memcpy(out, "GVAD", 4); out[4] = 1; out[5] = 0;
  rival_snapshot::write16(out+6, advertisementSize);
  memcpy(out+8, cert, rival_handshake::certificateSize); return true;
}
inline bool isAdvertisement(const uint8_t *p, size_t n) {
  return p && n == advertisementSize && !memcmp(p, "GVAD", 4) && p[4] == 1 &&
         p[5] == 0 && rival_snapshot::read16(p+6) == n;
}

template<size_t Capacity> class Coordinator {
  static_assert(Capacity > 0, "At least one peer slot is required");
  struct Slot {
    alignas(rival_handshake::Exchange) uint8_t storage[sizeof(rival_handshake::Exchange)];
    rival_handshake::Exchange *exchange = nullptr;
    rival_handshake::Crypto *exchangeCrypto = nullptr;
    rival_session::Table<1> session;
    Address address{};
    uint64_t id = 0, historyId = 0, localNonce = 0, remoteNonce = 0;
    uint32_t started = 0, candidateAt = 0, readyAt = 0, beganAt = 0, lastTx = 0, lastAuth = 0, sequence = 0;
    uint8_t cert[rival_handshake::certificateSize]{}, txKey[32]{}, rxKey[32]{};
    uint8_t lastIn[rival_handshake::responseSize]{}, lastOut[rival_handshake::responseSize]{};
    size_t inSize = 0, outSize = 0;
    bool ready = false, begun = false, authenticated = false;
  } slots[Capacity];
  uint8_t local[rival_handshake::certificateSize]{};
  uint64_t localId = 0;
  Send send;
  void *context;
  rival_envelope::HmacSha256 hmac;
  using EventReceiver = void (*)(void *, uint64_t, const rival_live::Event &, uint32_t);
  EventReceiver eventReceiver = nullptr;
  void *eventContext = nullptr;
  uint32_t lastVerify = 0;
  bool checked = false;

  void clear(Slot &s) {
    if (s.exchange) s.exchange->reset();
    if (s.historyId) s.session.close(s.historyId);
    s.id = s.localNonce = s.remoteNonce = 0;
    s.ready = s.begun = s.authenticated = false;
    s.inSize = s.outSize = s.sequence = 0;
    rival_handshake::erase(s.txKey, sizeof s.txKey);
    rival_handshake::erase(s.rxKey, sizeof s.rxKey);
    rival_handshake::erase(s.lastIn, sizeof s.lastIn);
    rival_handshake::erase(s.lastOut, sizeof s.lastOut);
  }
  void transmit(Slot &s, uint32_t now) {
    if (!s.outSize || !send) return;
    send(context, s.address, s.lastOut, s.outSize);
    s.lastTx = now;
  }
  Slot *byAddress(const Address &a) {
    for (auto &s : slots) if (s.id && same(s.address, a)) return &s;
    return nullptr;
  }
  Slot *byId(uint64_t id) {
    for (auto &s : slots) if (s.id == id) return &s;
    return nullptr;
  }
  bool readyId(uint64_t id) const {
    for (const auto &s : slots) if (s.id == id && s.ready) return true;
    return false;
  }
  Slot *allocate(uint64_t id) {
    for (auto &s : slots) if (s.exchange && !s.id && s.historyId == id) return &s;
    for (auto &s : slots) if (s.exchange && !s.id) return &s;
    return nullptr;
  }
  // Start a fresh exchange for this address. The original slot deadline is
  // unchanged when an address is replaced, so a copied certificate cannot
  // extend the reservation indefinitely.
  bool startExchange(Slot &s, const Address &a, uint32_t now) {
    s.exchange->reset();
    s.address = a; s.candidateAt = now;
    s.inSize = s.outSize = 0;
    rival_handshake::erase(s.lastIn, sizeof s.lastIn);
    rival_handshake::erase(s.lastOut, sizeof s.lastOut);
    if (localId < s.id) {
      if (!s.exchange->startInitiator(local, s.cert, now, s.lastOut, sizeof s.lastOut, s.outSize)) {
        clear(s); return false;
      }
      transmit(s, now);
    } else if (!s.exchange->startResponder(local, s.cert, now)) {
      clear(s); return false;
    }
    return true;
  }
  bool start(Slot &s, const Address &a, const uint8_t *cert, uint64_t id, uint32_t now) {
    if (s.historyId != id) {
      if (s.historyId) s.session.revoke(s.historyId);
      s.historyId = id;
      if (!s.session.provision(id)) return false;
    }
    s.id = id; s.started = now;
    memcpy(s.cert, cert, sizeof s.cert);
    return startExchange(s, a, now);
  }
  void onAdvertisement(const Address &a, const uint8_t *p, uint32_t now) {
    const uint8_t *cert = p+8;
    uint64_t id = rival_handshake::certificateId(cert);
    if (!id || id == localId || readyId(id) || byAddress(a)) return;
    if (Slot *existing = byId(id)) {
      // Only the exact already-verified certificate can replace a pending
      // address. MAC addresses remain hints. Periodic advertisements allow a
      // genuine device to recover from a copied certificate on another MAC.
      if (existing->exchange->state() != rival_handshake::State::WaitAck &&
          !memcmp(existing->cert, cert, sizeof existing->cert) &&
          uint32_t(now-existing->candidateAt) >= candidateLeaseMs)
        startExchange(*existing, a, now);
      return;
    }
    if (checked && uint32_t(now-lastVerify) < verifyIntervalMs) return;
    checked = true; lastVerify = now;
    Slot *s = allocate(id);
    if (!s || !s->exchange || !s->exchangeCrypto || !s->exchangeCrypto->certificate(cert)) return;
    start(*s, a, cert, id, now);
  }
  void onHandshake(Slot &s, const uint8_t *p, size_t n, uint32_t now) {
    if (n > sizeof s.lastIn || !p || n < 24 || memcmp(p, "GVHS", 4)) return;
    if (s.inSize == n && !memcmp(s.lastIn, p, n)) {
      if (uint32_t(now-s.lastTx) >= verifyIntervalMs) transmit(s, now);
      return;
    }
    if (s.ready) return;
    auto state = s.exchange->state();
    uint8_t type = 0; size_t expected = 0;
    if (state == rival_handshake::State::WaitHello) { type = 1; expected = rival_handshake::helloSize; }
    else if (state == rival_handshake::State::WaitResponse) { type = 2; expected = rival_handshake::responseSize; }
    else if (state == rival_handshake::State::WaitFinish) { type = 3; expected = rival_handshake::finishSize; }
    else if (state == rival_handshake::State::WaitAck) { type = 4; expected = rival_handshake::ackSize; }
    if (!type || !rival_handshake::matches(p, n, type, expected)) return;
    uint64_t a = localId < s.id ? localId : s.id, b = localId < s.id ? s.id : localId;
    if (rival_envelope::read64(p+8) != a || rival_envelope::read64(p+16) != b) return;
    size_t written = 0;
    uint8_t reply[rival_handshake::responseSize];
    if (!s.exchange->receive(p, n, now, reply, sizeof reply, written)) {
      // Invalid unauthenticated packets must leave the cached reply and
      // pending exchange intact. A local crypto failure or expiry can reset
      // the exchange to Idle and requires a fresh attempt.
      if (s.exchange->state() == rival_handshake::State::Idle) clear(s);
      return;
    }
    memcpy(s.lastIn, p, n); s.inSize = n;
    if (written) memcpy(s.lastOut, reply, written);
    s.outSize = written;
    if (s.exchange->state() == rival_handshake::State::Ready) {
      if (!s.exchange->session(s.txKey, s.rxKey, s.localNonce, s.remoteNonce) ||
          !s.localNonce || !s.remoteNonce || s.localNonce == s.remoteNonce) { clear(s); return; }
      s.exchange->reset();
      s.ready = true; s.readyAt = now;
      // An authenticated session wins over unauthenticated copies of its ID.
      for (auto &other : slots) if (&other != &s && other.id == s.id) clear(other);
    }
    if (written) transmit(s, now);
  }
  // A separate crypto adapter is required for each slot because an exchange
  // owns its ephemeral key. Kept outside Exchange for certificate checking.
public:
  void setEventReceiver(EventReceiver f, void *ctx) { eventReceiver=f; eventContext=ctx; }
  Coordinator(rival_handshake::Crypto *const *crypto, Send radio, void *ctx,
              rival_envelope::HmacSha256 mac) : send(radio), context(ctx), hmac(mac) {
    for (size_t i = 0; i < Capacity; ++i) if (crypto && crypto[i]) {
      bool duplicate = false;
      for (size_t j = 0; j < i; ++j) if (slots[j].exchangeCrypto == crypto[i]) duplicate = true;
      if (duplicate) continue;
      slots[i].exchangeCrypto = crypto[i];
      slots[i].exchange = new (slots[i].storage) rival_handshake::Exchange(*crypto[i]);
    }
  }
  Coordinator(const Coordinator &) = delete;
  Coordinator &operator=(const Coordinator &) = delete;
  ~Coordinator() {
    for (auto &s : slots) if (s.exchange) { clear(s); s.exchange->~Exchange(); }
  }
  void end() {
    for (auto &s : slots) if (s.exchange) {
      clear(s);
      if (s.historyId) s.session.revoke(s.historyId);
      s.historyId = 0;
    }
    localId = 0; memset(local, 0, sizeof local); checked = false;
  }
  bool begin(const uint8_t *cert) {
    end();
    if (!cert || !slots[0].exchangeCrypto || memcmp(cert, "GVC1", 4) ||
        !slots[0].exchangeCrypto->certificate(cert)) return false;
    uint64_t id = rival_handshake::certificateId(cert);
    if (!id) return false;
    memcpy(local, cert, sizeof local); localId = id; return true;
  }
  bool usesAddress(const Address &address) const {
    for (const auto &s : slots) if (s.id && same(s.address, address)) return true;
    return false;
  }
  // Call often; handshake lifetime is fixed and unauthenticated traffic never
  // refreshes an established session. The responder retries its final ACK.
  void tick(uint32_t now) {
    for (auto &s : slots) if (s.id) {
      if (!s.ready && uint32_t(now-s.started) >= rival_handshake::timeoutMs) { clear(s); continue; }
      if (s.ready && uint32_t(now-(s.authenticated?s.lastAuth:s.readyAt)) >=
          (s.authenticated ? rival_session::Table<1>::timeoutMs : rival_handshake::timeoutMs)) {
        clear(s); continue;
      }
      if (s.begun && !s.authenticated &&
          uint32_t(now-s.beganAt) >= rival_session::Table<1>::timeoutMs) { clear(s); continue; }
      if (s.ready && uint32_t(now-s.readyAt) >= rival_handshake::timeoutMs) s.outSize = 0;
      if (s.outSize && uint32_t(now-s.lastTx) >= retryMs) transmit(s, now);
    }
  }
  // Returns true only when a fresh authenticated snapshot is published.
  bool receive(const Address &a, const uint8_t *p, size_t n, uint32_t now,
               rival_snapshot::Snapshot &out, uint64_t &peerId) {
    if (!localId || !p) return false;
    tick(now);
    if (isAdvertisement(p, n)) { onAdvertisement(a, p, now); return false; }
    Slot *s = byAddress(a);
    if (!s) return false;
    if (n >= 4 && !memcmp(p, "GVHS", 4)) { onHandshake(*s, p, n, now); return false; }
    if (s->ready && s->authenticated && n==rival_live::wireSize && !memcmp(p,"GVLE",4)) {
      rival_session::Frame f{}; rival_live::Event event;
      if (!rival_live::decode(p,n,s->id,localId,s->rxKey,sizeof s->rxKey,hmac,f,event) ||
          f.echoNonce!=s->localNonce || f.senderNonce!=s->remoteNonce ||
          s->session.accept(s->id,f,now)!=rival_session::Result::Accepted) return false;
      s->lastAuth=now;
      if (eventReceiver) eventReceiver(eventContext,s->id,event,now);
      return false;
    }
    if (!s->ready || n != rival_envelope::wireSize) return false;
    rival_session::Frame f{}; rival_snapshot::Snapshot snap;
    if (!rival_envelope::decode(p, n, s->id, localId, s->rxKey, sizeof s->rxKey, hmac, f, snap) ||
        f.echoNonce != s->localNonce || f.senderNonce != s->remoteNonce) return false;
    if (!s->begun) {
      if (!s->session.begin(s->id, s->localNonce, now)) return false;
      s->begun = true; s->beganAt = now;
    }
    if (s->session.accept(s->id, f, now) != rival_session::Result::Accepted) return false;
    s->authenticated = true; s->lastAuth = now; s->outSize = 0;
    out = snap; peerId = s->id; return true;
  }
  bool sendSnapshot(uint64_t id, const rival_snapshot::Snapshot &snapshot, uint32_t now) {
    tick(now);
    if (!send || snapshot.tribeId != localId) return false;
    for (auto &s : slots) if (s.id == id && s.ready) {
      if (s.sequence == UINT32_MAX) { clear(s); return false; }
      rival_session::Frame f{localId, s.remoteNonce, s.localNonce, s.sequence+1, snapshot.revision};
      uint8_t wire[rival_envelope::wireSize];
      if (!rival_envelope::encode(f, id, snapshot, s.txKey, sizeof s.txKey, hmac, wire, sizeof wire)) return false;
      ++s.sequence;
      return send(context, s.address, wire, sizeof wire);
    }
    return false;
  }
  bool sendEvent(uint64_t id, const rival_live::Event &event, uint32_t revision, uint32_t now) {
    tick(now);
    if (!send || !revision) return false;
    for (auto &s : slots) if (s.id==id && s.ready && s.authenticated) {
      if (s.sequence==UINT32_MAX) { clear(s); return false; }
      rival_session::Frame f{localId,s.remoteNonce,s.localNonce,s.sequence+1,revision};
      uint8_t wire[rival_live::wireSize];
      if (!rival_live::encode(f,id,event,s.txKey,sizeof s.txKey,hmac,wire,sizeof wire)) return false;
      ++s.sequence;
      return send(context,s.address,wire,sizeof wire);
    }
    return false;
  }
  // Call periodically to keep established sessions alive. Returns the number
  // of frames accepted by the radio callback, not delivery acknowledgments.
  size_t publish(const rival_snapshot::Snapshot &snapshot, uint32_t now) {
    tick(now);
    size_t sent = 0;
    for (auto &s : slots) if (s.id && s.ready && sendSnapshot(s.id, snapshot, now)) ++sent;
    return sent;
  }
};
}
