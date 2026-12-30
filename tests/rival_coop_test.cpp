#include "rival_coop.h"
#include <assert.h>
#include <string.h>

using namespace rival_coop;
using Records = living_legendary::Records;
using Trophy = living_legendary::TrophyId;
constexpr Enemy ash = Enemy::AshWyrm;

static State reboot(const State &s) {
  uint8_t bytes[saveSize];
  State restored;
  assert(encode(s,bytes,sizeof bytes));
  assert(decode(bytes,sizeof bytes,restored));
  uint8_t again[saveSize];
  assert(encode(restored,again,sizeof again) && !memcmp(bytes,again,sizeof bytes));
  return restored;
}

int main() {
  Records locked, unlocked;
  assert(living_legendary::unlock(unlocked,{3,0,0}));
  State a,b;
  assert(valid(a) && !blocksActivities(a));
  assert(!canInvite(locked,ash) && canInvite(unlocked,ash));
  assert(!canInvite(unlocked,Enemy::IronColossus));
  assert(!prepareOffer(a,22,ash,100,1,locked));
  assert(!prepareOffer(a,0,ash,100,1,unlocked));
  assert(!prepareOffer(a,22,ash,39,1,unlocked));
  assert(!prepareOffer(a,22,ash,100,7,unlocked));
  assert(prepareOffer(a,22,ash,100,2,unlocked));
  assert(a.localSerial==1 && a.originator && blocksActivities(a));
  a=reboot(a);
  // The receiver has no local unlock. The authenticated originator supplies it.
  assert(!prepareAccept(b,11,a.localSerial,ash,100,2,false,80,3));
  assert(!prepareAccept(b,11,0,ash,100,2,true,80,3));
  assert(!prepareAccept(b,11,a.localSerial,Enemy::Raiders,100,2,true,80,3));
  assert(prepareAccept(b,11,a.localSerial,ash,100,2,true,80,3));
  assert(b.peerSerial==a.localSerial && !b.originator);
  b=reboot(b);
  assert(!clear(b) && clear(a)); // Only the unbound originator can cancel.
  // Recreate the unbound originator after its permitted cancellation.
  assert(prepareOffer(a,22,ash,100,2,unlocked) && a.localSerial==2);
  assert(rejected(b,11,b.localSerial,b.peerSerial));
  assert(prepareAccept(b,11,a.localSerial,ash,100,2,true,80,3));
  assert(!bind(a,23,a.localSerial,b.localSerial,ash,80,3));
  assert(!bind(a,22,a.localSerial-1,b.localSerial,ash,80,3));
  assert(bind(a,22,a.localSerial,b.localSerial,ash,80,3));
  a=reboot(a);
  assert(!clear(a)); // Commit may already be in flight.
  assert(!bind(a,22,a.localSerial,b.localSerial,ash,81,3));
  assert(commit(b,11,b.localSerial,a.localSerial,ash,100,2));
  b=reboot(b); // Lost Ack: duplicate Commit cannot reset the fight.
  assert(!advance(b,17).settled && b.remaining==fightSeconds-17);
  assert(commit(b,11,b.localSerial,a.localSerial,ash,100,2) && b.remaining==fightSeconds-17);
  assert(commit(a,22,a.localSerial,b.localSerial,ash,80,3));
  a=reboot(a);
  assert(!clear(a));
  auto wa=advance(a,fightSeconds);
  auto wb=advance(b,fightSeconds);
  assert(wa.settled && wa.victory && wa.quarters==8 && wa.enemy==ash);
  assert(wb.settled && wb.victory && wb.quarters==8);
  assert(record(unlocked,wa)==Trophy::AshScale);
  assert(record(locked,wb)==Trophy::AshScale && living_legendary::owns(locked,Trophy::AshScale));
  a=reboot(a); b=reboot(b);
  assert(!clear(a) && !clear(b)); // A lost final acknowledgment remains recoverable.
  assert(!markAcknowledged(a,23,a.localSerial,b.localSerial));
  assert(markAcknowledged(a,22,a.localSerial,b.localSerial));
  assert(markAcknowledged(b,11,b.localSerial,a.localSerial));
  assert(markAcknowledged(a,22,a.localSerial,b.localSerial));
  a=reboot(a); b=reboot(b);
  assert(!advance(a,UINT64_MAX).settled && !advance(b,UINT64_MAX).settled);
  assert(commit(a,22,a.localSerial,b.localSerial,ash,80,3));
  assert(!advance(a,1).settled);
  uint64_t old=a.localSerial;
  assert(clear(a) && a.counter==old);
  assert(prepareOffer(a,22,ash,40,1,unlocked) && a.localSerial>old);
  assert(!commit(a,22,old,b.localSerial,ash,80,3));
  assert(clear(a));

  // Losing encounters give normal recovery, never a trophy or duplicate credit.
  assert(prepareOffer(a,22,Enemy::MoonStag,40,1,[]{
    Records r; living_legendary::unlock(r,{0,0,3}); return r;
  }()));
  assert(prepareAccept(b,11,99,Enemy::MoonStag,40,1,true,40,1)==false); // b still complete
  assert(clear(b));
  assert(prepareAccept(b,11,a.localSerial,Enemy::MoonStag,40,1,true,40,1));
  assert(commit(a,22,a.localSerial,b.localSerial,Enemy::MoonStag,40,1));
  assert(commit(b,11,b.localSerial,a.localSerial,Enemy::MoonStag,40,1));
  auto loss=advance(a,fightSeconds+5);
  assert(loss.settled && !loss.victory && loss.quarters==1 && a.phase==Phase::Recovering);
  assert(a.remaining==recoverySeconds-5 && blocksActivities(a) && !clear(a));
  assert(record(unlocked,loss)==Trophy::None);
  a=reboot(a);
  assert(markAcknowledged(a,22,a.localSerial,b.localSerial));
  assert(!advance(a,recoverySeconds).settled && a.phase==Phase::Complete && clear(a));
  auto longLoss=advance(b,UINT64_MAX);
  assert(longLoss.settled && !longLoss.victory && b.phase==Phase::Complete);
  assert(!advance(b,1).settled);

  uint8_t bytes[saveSize];
  assert(!encode(b,bytes,saveSize-1) && encode(b,bytes,saveSize));
  State unchanged;
  assert(!decode(bytes,saveSize-1,unchanged));
  for (unsigned i=45;i<48;++i) {
    bytes[i]=1; assert(!decode(bytes,saveSize,unchanged)); bytes[i]=0;
  }
  bytes[44]=2; assert(!decode(bytes,saveSize,unchanged)); bytes[44]=0;
  bytes[41]=2; assert(!decode(bytes,saveSize,unchanged)); bytes[41]=0;
  bytes[40]=255; assert(!decode(bytes,saveSize,unchanged));
  State exhausted; exhausted.counter=UINT64_MAX;
  assert(valid(exhausted) && !prepareOffer(exhausted,22,ash,100,1,unlocked));
  State invalid; invalid.phase=Phase::Fighting;
  assert(!valid(invalid) && blocksActivities(invalid));
}
