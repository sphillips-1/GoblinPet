#pragma once
// Included after rival_runtime.h and local_camp.h on LCD-2 only.
namespace rival_runtime {
inline bool sendLive(void *, uint64_t peer, const rival_live::Event &e, uint32_t now) {
  return instance().sendEvent(peer,e,now);
}
inline rival_coop::Enemy legendEnemy(uint8_t index) {
  return index>=1 && index<=living_legendary::legendCount
    ? living_legendary::catalog(index-1).enemy : rival_coop::Enemy::None;
}
inline bool checkpointLive(void *, uint64_t peer, const rival_live::Event &e,
                           bool initiator, rival_live::Phase phase) {
  auto &training=localCamp::activation.training;
  const auto &s=training.rivalCoop();
  const uint64_t local=initiator ? e.transaction : e.secondSerial;
  const uint64_t remote=initiator ? e.secondSerial : e.transaction;
  const uint32_t power=initiator ? e.secondPower : e.firstPower;
  const uint8_t die=initiator ? e.secondDie : e.firstDie;
  const auto enemy=legendEnemy(e.legend);
  if (s.localSerial!=local || s.originator!=initiator || power>UINT16_MAX) return false;
  auto result=phase==rival_live::Phase::Confirmed
    ? training.markCoopAcknowledged(training.rivalRallyId(),peer,local,remote)
    : training.bindCoop(training.rivalRallyId(),peer,local,remote,enemy,
        uint16_t(power),die,localCamp::monoSeconds(),phase==rival_live::Phase::Committed);
  return result==chieftain::Outcome::Saved || result==chieftain::Outcome::Unchanged ||
         result==chieftain::Outcome::Completed;
}
inline rival_live::Session &live() {
  static rival_live::Session s;
  static bool configured=(s.setSender(sendLive,nullptr),s.setCheckpoint(checkpointLive,nullptr),true);
  (void)configured; return s;
}
inline bool restoreLive(uint32_t now) {
  const auto &s=localCamp::activation.training.rivalCoop();
  if (s.phase==rival_coop::Phase::Idle) return true;
  uint8_t legend=0;
  for (unsigned i=0;i<living_legendary::legendCount;++i)
    if (living_legendary::catalog(i).enemy==s.enemy) legend=uint8_t(i+1);
  rival_live::Event e;
  e.kind=rival_live::Kind::Accept; e.mode=rival_live::Mode::Cooperative; e.legend=legend;
  if (!s.peerSerial && s.originator && s.phase==rival_coop::Phase::Prepared)
    return live().invite(s.peerId,e.mode,s.localSerial,s.localPower,s.localDie,now,legend);
  e.transaction=s.originator ? s.localSerial : s.peerSerial;
  e.secondSerial=s.originator ? s.peerSerial : s.localSerial;
  e.firstPower=s.originator ? s.localPower : s.peerPower;
  e.secondPower=s.originator ? s.peerPower : s.localPower;
  e.firstDie=s.originator ? s.localDie : s.peerDie;
  e.secondDie=s.originator ? s.peerDie : s.localDie;
  return live().restore(s.peerId,e,s.originator,s.phase!=rival_coop::Phase::Prepared,now,s.acknowledged);
}
inline void serviceLive(uint32_t now) {
  static bool restored=false;
  if (!localCamp::activation.training.ready()) return;
  if (!restored) { restored=restoreLive(now); if (!restored) return; }
  static uint32_t lastRetry=0;
  if (live().view().status==rival_live::Status::Interrupted &&
      live().view().mode==rival_live::Mode::Cooperative && !live().view().rejected &&
      uint32_t(now-lastRetry)>=5000) {
    const auto &s=localCamp::activation.training.rivalCoop();
    if (s.phase==rival_coop::Phase::Prepared && s.peerId==live().view().peer) live().retry(now);
    lastRetry=now;
  }
  uint64_t peer=0; rival_live::Event e;
  for (unsigned i=0;i<4 && instance().pollEvent(peer,e);++i) {
    if (!multiplayer::enabled) {
      const auto &s=localCamp::activation.training.rivalCoop();
      const uint64_t transaction=s.originator ? s.localSerial : s.peerSerial;
      const bool recovery=multiplayer::matchesRecovery(e.mode==rival_live::Mode::Cooperative,
        peer,e.transaction,s.phase!=rival_coop::Phase::Idle,s.peerId,transaction);
      const bool confirmation=e.mode==rival_live::Mode::Cooperative &&
        multiplayer::canAcknowledge(e.kind==rival_live::Kind::Confirm,e.secondSerial,
                                  s.counter,s.localSerial,s.originator,s.acknowledged);
      if (!recovery && !confirmation) continue;
    }
    // A lost ConfirmAck can arrive after the responder released an already
    // confirmed journal. A consumed serial cannot be reused. Echo only the
    // authenticated confirmation, with no save mutation or reward.
    if (e.mode==rival_live::Mode::Cooperative && e.kind==rival_live::Kind::Confirm) {
      const auto &s=localCamp::activation.training.rivalCoop();
      if (multiplayer::canAcknowledge(true,e.secondSerial,s.counter,s.localSerial,
                                      s.originator,s.acknowledged)) {
        e.kind=rival_live::Kind::ConfirmAck; instance().sendEvent(peer,e,now); continue;
      }
    }
    if (e.kind==rival_live::Kind::Invite || e.kind==rival_live::Kind::Accept) {
      rival_snapshot::Snapshot snapshot;
      if (!instance().snapshot(peer,now,snapshot)) continue;
      uint32_t power=0;
      for (const auto &leader:snapshot.leaders) power+=leader.power;
      if (power!=(e.kind==rival_live::Kind::Invite ? e.firstPower : e.secondPower)) continue;
    }
    live().receive(peer,e,now);
  }
  live().tick(now);
}
} // namespace rival_runtime
