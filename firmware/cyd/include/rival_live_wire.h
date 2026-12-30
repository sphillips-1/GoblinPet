#pragma once
#include "rival_envelope.h"
#include "rival_challenge.h"

namespace rival_live {
enum class Mode : uint8_t { Friendly = 1, Tribal, Cooperative };
enum class Kind : uint8_t { Invite = 1, Accept, Commit, Ack, Reject, Cancel, Confirm, ConfirmAck };
struct Event {
  Kind kind = Kind::Invite;
  Mode mode = Mode::Friendly;
  uint64_t transaction = 0;
  uint32_t firstPower = 0, secondPower = 0;
  uint8_t firstDie = 0, secondDie = 0;
  uint64_t secondSerial = 0;
  uint8_t legend = 0;
  Event() = default;
  Event(Kind k, Mode m, uint64_t t, uint32_t p1, uint32_t p2, uint8_t d1,
        uint8_t d2, uint64_t serial, uint8_t l)
    : kind(k), mode(m), transaction(t), firstPower(p1), secondPower(p2),
      firstDie(d1), secondDie(d2), secondSerial(serial), legend(l) {}
};
inline bool valid(const Event &e) {
  if (e.mode < Mode::Friendly || e.mode > Mode::Cooperative || !e.transaction ||
      !e.firstPower || e.firstDie < 1 || e.firstDie > 6) return false;
  if (e.mode == Mode::Cooperative ? (e.legend<1 || e.legend>3) : e.legend!=0) return false;
  if (e.mode == Mode::Cooperative && (e.firstPower<40 || e.firstPower>216 || e.secondPower>216 ||
      (e.secondPower && e.secondPower<40))) return false;
  if (e.kind == Kind::Invite || e.kind == Kind::Reject || e.kind == Kind::Cancel)
    return !e.secondPower && !e.secondDie && !e.secondSerial;
  return (e.kind == Kind::Accept || e.kind == Kind::Commit || e.kind == Kind::Ack ||
          (e.mode == Mode::Cooperative && (e.kind == Kind::Confirm || e.kind == Kind::ConfirmAck))) &&
    e.secondPower && e.secondDie >= 1 && e.secondDie <= 6 &&
    ((e.mode == Mode::Cooperative) == bool(e.secondSerial));
}
inline bool sameOffer(const Event &a, const Event &b) {
  return a.mode == b.mode && a.transaction == b.transaction &&
    a.firstPower == b.firstPower && a.firstDie == b.firstDie && a.legend == b.legend;
}
inline bool sameResult(const Event &a, const Event &b) {
  return sameOffer(a,b) && a.secondPower == b.secondPower && a.secondDie == b.secondDie &&
    a.secondSerial == b.secondSerial;
}

// Separate authenticated message type. The enclosing session shares its
// sequence and revision space with snapshots. Retransmit with a fresh sequence.
constexpr size_t payloadSize = 32;
constexpr size_t signedSize = rival_envelope::headerSize + payloadSize;
constexpr size_t wireSize = signedSize + rival_envelope::tagSize;
static_assert(wireSize <= 250, "Live event exceeds ESP-NOW payload");
inline bool encode(const rival_session::Frame &f, uint64_t recipient, const Event &e,
                   const uint8_t *key, size_t keySize, rival_envelope::HmacSha256 hmac,
                   uint8_t *out, size_t capacity) {
  if (!f.id || !recipient || f.id == recipient || !f.senderNonce || !f.echoNonce ||
      f.senderNonce == f.echoNonce || !f.sequence || !f.revision || !valid(e) ||
      !rival_envelope::validKey(key,keySize) || !hmac || !out || capacity < wireSize) return false;
  uint8_t data[wireSize]{};
  memcpy(data,"GVLE",4); rival_snapshot::write16(data+4,1);
  rival_snapshot::write16(data+6,wireSize);
  rival_envelope::write64(data+8,f.id); rival_envelope::write64(data+16,recipient);
  rival_envelope::write64(data+24,f.echoNonce); rival_envelope::write64(data+32,f.senderNonce);
  rival_snapshot::write32(data+40,f.sequence); rival_snapshot::write32(data+44,f.revision);
  uint8_t *p=data+rival_envelope::headerSize;
  p[0]=uint8_t(e.kind); p[1]=uint8_t(e.mode); p[2]=e.firstDie; p[3]=e.secondDie;
  rival_envelope::write64(p+4,e.transaction);
  rival_snapshot::write32(p+12,e.firstPower); rival_snapshot::write32(p+16,e.secondPower);
  rival_envelope::write64(p+20,e.secondSerial); p[28]=e.legend;
  if (!hmac(key,keySize,data,signedSize,data+signedSize)) return false;
  memcpy(out,data,wireSize); return true;
}
inline bool decode(const uint8_t *p, size_t n, uint64_t sender, uint64_t recipient,
                   const uint8_t *key, size_t keySize, rival_envelope::HmacSha256 hmac,
                   rival_session::Frame &frame, Event &event) {
  if (!p || n != wireSize || !sender || !recipient || sender == recipient ||
      !rival_envelope::validKey(key,keySize) || !hmac || memcmp(p,"GVLE",4) ||
      rival_snapshot::read16(p+4)!=1 || rival_snapshot::read16(p+6)!=wireSize ||
      rival_envelope::read64(p+8)!=sender || rival_envelope::read64(p+16)!=recipient) return false;
  uint8_t tag[rival_envelope::tagSize];
  if (!hmac(key,keySize,p,signedSize,tag) || !rival_envelope::equalTag(tag,p+signedSize)) return false;
  rival_session::Frame f{sender,rival_envelope::read64(p+24),rival_envelope::read64(p+32),
    rival_snapshot::read32(p+40),rival_snapshot::read32(p+44)};
  const uint8_t *q=p+rival_envelope::headerSize;
  Event e{Kind(q[0]),Mode(q[1]),rival_envelope::read64(q+4),rival_snapshot::read32(q+12),
    rival_snapshot::read32(q+16),q[2],q[3],rival_envelope::read64(q+20),q[28]};
  if (q[29] || q[30] || q[31] || !f.echoNonce || !f.senderNonce || f.echoNonce==f.senderNonce ||
      !f.sequence || !f.revision || !valid(e)) return false;
  frame=f; event=e; return true;
}
} // namespace rival_live
