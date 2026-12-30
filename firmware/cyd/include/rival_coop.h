#pragma once
// Durable cooperative encounter journal. All mutations and any returned award
// must be committed in the same local save transaction. Transport authenticates
// peerId and the initiator's unlock claim before calling prepareAccept/commit.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "living_legendary.h"

namespace rival_coop {
using Enemy = living_legendary::EnemyId;
enum class Phase : uint8_t { Idle, Prepared, Fighting, Recovering, Complete };
constexpr uint16_t fightSeconds = 120, recoverySeconds = 180;
constexpr size_t saveSize = 48;
struct State {
  uint64_t counter = 0;     // Never reset or wrap, including after cancellation.
  uint64_t localSerial = 0, peerId = 0, peerSerial = 0;
  Enemy enemy = Enemy::None;
  uint16_t localPower = 0, peerPower = 0;
  uint8_t localDie = 0, peerDie = 0;
  Phase phase = Phase::Idle;
  bool originator = false;
  bool acknowledged = false;
  uint16_t remaining = 0;
};
inline bool powerValid(uint16_t p) { return p >= 40 && p <= 216; }
inline bool dieValid(uint8_t d) { return d >= 1 && d <= 6; }
inline bool won(const State &s) {
  return uint32_t(s.localPower) + s.peerPower + s.localDie + s.peerDie >=
         living_legendary::fixedPower(s.enemy);
}
inline bool valid(const State &s) {
  if (s.phase == Phase::Idle)
    return !s.localSerial && !s.peerId && !s.peerSerial && s.enemy == Enemy::None &&
      !s.localPower && !s.peerPower && !s.localDie && !s.peerDie && !s.originator &&
      !s.acknowledged && !s.remaining;
  if (!s.localSerial || s.localSerial != s.counter || !s.peerId ||
      !living_legendary::find(s.enemy) || !powerValid(s.localPower) || !dieValid(s.localDie)) return false;
  const bool unbound = !s.peerSerial && !s.peerPower && !s.peerDie;
  const bool bound = s.peerSerial && powerValid(s.peerPower) && dieValid(s.peerDie);
  if ((!unbound && !bound) || (unbound && (!s.originator || s.phase != Phase::Prepared))) return false;
  switch (s.phase) {
    case Phase::Prepared: return !s.remaining && !s.acknowledged;
    case Phase::Fighting: return bound && s.remaining && s.remaining <= fightSeconds;
    case Phase::Recovering: return bound && !won(s) && s.remaining && s.remaining <= recoverySeconds;
    case Phase::Complete: return bound && !s.remaining;
    default: return false;
  }
}
inline bool canInvite(const living_legendary::Records &records, Enemy enemy) {
  const auto *legend = living_legendary::find(enemy);
  return legend && living_legendary::valid(records) && (records.unlocked & legend->bit);
}
// The originator may invite only for a locally unlocked legend. Both sides
// freeze their actual power and die once; retries reuse the persisted values.
inline bool prepareOffer(State &s, uint64_t peerId, Enemy enemy, uint16_t power,
                         uint8_t die, const living_legendary::Records &records) {
  if (!valid(s) || s.phase != Phase::Idle || s.counter == UINT64_MAX || !peerId ||
      !canInvite(records,enemy) || !powerValid(power) || !dieValid(die)) return false;
  State next;
  next.counter=s.counter+1; next.localSerial=next.counter; next.peerId=peerId;
  next.enemy=enemy; next.localPower=power; next.localDie=die;
  next.phase=Phase::Prepared; next.originator=true;
  s=next; return true;
}
// Called after explicit local consent. The authenticated originator asserted
// the selected legend was unlocked on its device. The recipient need not own
// that unlock. A fresh local serial binds the reply to this specific consent.
inline bool prepareAccept(State &s, uint64_t peerId, uint64_t peerSerial, Enemy enemy,
                          uint16_t peerPower, uint8_t peerDie, bool peerUnlocked,
                          uint16_t localPower, uint8_t localDie) {
  if (!valid(s) || s.phase != Phase::Idle || s.counter == UINT64_MAX ||
      !peerId || !peerSerial || !peerUnlocked || !living_legendary::find(enemy) ||
      !powerValid(peerPower) || !dieValid(peerDie) || !powerValid(localPower) ||
      !dieValid(localDie)) return false;
  State next;
  next.counter=s.counter+1; next.localSerial=next.counter; next.peerId=peerId;
  next.peerSerial=peerSerial; next.enemy=enemy; next.peerPower=peerPower; next.peerDie=peerDie;
  next.localPower=localPower; next.localDie=localDie; next.phase=Phase::Prepared;
  s=next; return true;
}
// Persist the accepted peer contribution before transmitting Commit. A
// repeated matching acceptance never changes the frozen contribution.
inline bool bind(State &s, uint64_t peerId, uint64_t localSerial, uint64_t peerSerial,
                 Enemy enemy, uint16_t peerPower, uint8_t peerDie) {
  if (!valid(s) || s.phase == Phase::Idle || s.peerId != peerId ||
      s.localSerial != localSerial || !peerSerial || s.enemy != enemy ||
      !powerValid(peerPower) || !dieValid(peerDie)) return false;
  if (s.peerSerial && (s.peerSerial != peerSerial || s.peerPower != peerPower || s.peerDie != peerDie))
    return false;
  s.peerSerial=peerSerial; s.peerPower=peerPower; s.peerDie=peerDie;
  return true;
}
// Call only for an authenticated commit/ack addressed to the current local
// serial. A repeated matching commit succeeds without resetting any timer.
inline bool commit(State &s, uint64_t peerId, uint64_t localSerial, uint64_t peerSerial,
                   Enemy enemy, uint16_t peerPower, uint8_t peerDie) {
  if (!bind(s,peerId,localSerial,peerSerial,enemy,peerPower,peerDie)) return false;
  if (s.phase != Phase::Prepared) return true;
  s.phase=Phase::Fighting; s.remaining=fightSeconds; return true;
}
// Acknowledge only after the live protocol establishes that the peer has
// durably committed. Retries are harmless and never change the timer.
inline bool markAcknowledged(State &s,uint64_t peerId,uint64_t localSerial,uint64_t peerSerial) {
  if (!valid(s) || (s.phase!=Phase::Fighting && s.phase!=Phase::Recovering && s.phase!=Phase::Complete) ||
      s.peerId!=peerId || s.localSerial!=localSerial || s.peerSerial!=peerSerial) return false;
  s.acknowledged=true; return true;
}
struct Award {
  bool settled = false, victory = false;
  Enemy enemy = Enemy::None;
  uint8_t quarters = 0;
};
// Persist the resulting state, practice and trophy together. Repeated calls
// after settlement cannot return another award. Recovery blocks all activities.
inline Award advance(State &s, uint64_t elapsed) {
  Award award;
  if (!valid(s)) return award;
  if (s.phase == Phase::Fighting) {
    if (elapsed < s.remaining) { s.remaining-=uint16_t(elapsed); return award; }
    elapsed-=s.remaining;
    award.settled=true; award.victory=won(s); award.enemy=s.enemy;
    award.quarters=award.victory ? 8 : 1;
    s.phase=award.victory ? Phase::Complete : Phase::Recovering;
    s.remaining=award.victory ? 0 : recoverySeconds;
  }
  if (s.phase == Phase::Recovering) {
    if (elapsed < s.remaining) s.remaining-=uint16_t(elapsed);
    else { s.remaining=0; s.phase=Phase::Complete; }
  }
  return award;
}
// A cooperative victory earns the same unique catalog trophy for each tribe,
// even when the other tribe provided the unlock. Never add duplicate trophies.
inline living_legendary::TrophyId record(living_legendary::Records &records, const Award &award) {
  const auto *legend=living_legendary::find(award.enemy);
  if (!award.settled || !award.victory || !legend || !living_legendary::valid(records))
    return living_legendary::TrophyId::None;
  records.unlocked |= legend->bit;
  return living_legendary::recordVictory(records,award.enemy);
}
// Cancel an unbound invitation or release a completed encounter. A bound
// transaction may already have a Commit in flight and cannot be abandoned
// safely without an authenticated rejection from the peer.
inline bool clear(State &s) {
  if (!valid(s) || (!(s.phase == Phase::Complete && s.acknowledged) &&
      !(s.phase == Phase::Prepared && s.originator && !s.peerSerial))) return false;
  const uint64_t counter=s.counter;
  s=State{}; s.counter=counter; return true;
}
// The responder may decline a still-prepared transaction. Persist this
// transition before sending an authenticated rejection to the originator.
// The originator may clear its bound transaction only on that rejection.
inline bool rejected(State &s,uint64_t peerId,uint64_t localSerial,uint64_t peerSerial) {
  if (!valid(s) || s.phase!=Phase::Prepared || !peerSerial || s.peerId!=peerId ||
      s.localSerial!=localSerial || s.peerSerial!=peerSerial) return false;
  const uint64_t counter=s.counter;
  s=State{}; s.counter=counter; return true;
}
inline bool blocksActivities(const State &s) { return !valid(s) || s.phase != Phase::Idle; }

inline void put(uint8_t *p,uint64_t n,unsigned bytes) {
  for (unsigned i=0;i<bytes;++i) p[i]=uint8_t(n>>(8*i));
}
inline uint64_t get(const uint8_t *p,unsigned bytes) {
  uint64_t n=0;
  for (unsigned i=0;i<bytes;++i) n |= uint64_t(p[i])<<(8*i);
  return n;
}
// Fixed-width little-endian extension. The enclosing save supplies the CRC.
inline bool encode(const State &s,uint8_t *p,size_t n) {
  if (!p || n<saveSize || !valid(s)) return false;
  memset(p,0,saveSize);
  put(p,s.counter,8); put(p+8,s.localSerial,8); put(p+16,s.peerId,8); put(p+24,s.peerSerial,8);
  put(p+32,uint16_t(s.enemy),2); put(p+34,s.localPower,2); put(p+36,s.peerPower,2);
  p[38]=s.localDie; p[39]=s.peerDie; p[40]=uint8_t(s.phase); p[41]=s.originator ? 1 : 0;
  put(p+42,s.remaining,2); p[44]=s.acknowledged ? 1 : 0; return true;
}
inline bool decode(const uint8_t *p,size_t n,State &out) {
  if (!p || n!=saveSize || p[41]>1 || p[44]>1 || p[45] || p[46] || p[47]) return false;
  State s;
  s.counter=get(p,8); s.localSerial=get(p+8,8); s.peerId=get(p+16,8); s.peerSerial=get(p+24,8);
  s.enemy=Enemy(get(p+32,2)); s.localPower=uint16_t(get(p+34,2)); s.peerPower=uint16_t(get(p+36,2));
  s.localDie=p[38]; s.peerDie=p[39]; s.phase=Phase(p[40]); s.originator=p[41]!=0;
  s.remaining=uint16_t(get(p+42,2));
  s.acknowledged=p[44]!=0;
  if (!valid(s)) return false;
  out=s; return true;
}
} // namespace rival_coop
