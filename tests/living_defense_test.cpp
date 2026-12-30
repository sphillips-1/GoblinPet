// Arduino defines this function-like macro before firmware headers.
#define bit(b) (1UL << (b))
#include "living_defense.h"
#undef bit
#include <cassert>

using namespace living_defense;
using living_legendary::EnemyId;

int main() {
  const uint16_t weak[slots]={10,15,20,25};
  const uint16_t strong[slots]={60,60,60,60};
  const uint16_t zero[slots]={0,0,0,0};
  State s;
  assert(valid(s) && !terminal(s) && !won(s));
  assert(!slotBit(4) && slotBit(3)==8 && !rewardQuarters(s,0));
  assert(!begin(s,EnemyId::None,0,1,noPatrol,0,weak));
  assert(!begin(s,EnemyId::Raiders,101,1,noPatrol,0,weak));
  assert(!begin(s,EnemyId::Raiders,0,0,noPatrol,0,weak));
  assert(!begin(s,EnemyId::Raiders,0,7,noPatrol,0,weak));
  assert(!begin(s,EnemyId::Raiders,0,1,4,15,weak));
  assert(!begin(s,EnemyId::Raiders,0,1,1,1,weak));
  assert(!begin(s,EnemyId::Raiders,0,1,noPatrol,16,weak));
  assert(!begin(s,EnemyId::Raiders,0,1,noPatrol,1,zero));
  assert(valid(s) && s.phase==Phase::Idle);

  // Patrol wins, and no other group receives credit or recovery.
  assert(begin(s,EnemyId::Raiders,0,1,0,15,strong));
  assert(s.enemyPower==55 && s.participants==1 && s.phase==Phase::Intercept);
  assert(!begin(s,EnemyId::Beast,0,1,noPatrol,15,strong));
  assert(!joinReady(s,2,strong));
  assert(finishPhase(s,15,strong) && s.phase==Phase::InterceptWon);
  assert(terminal(s) && won(s) && rewardQuarters(s,0)==8 && !rewardQuarters(s,1));
  assert(!needsRecovery(s,0) && !finishPhase(s,15,strong));

  // Patrol falls, idle groups enter camp, a later job completes and joins.
  s=State{};
  assert(begin(s,EnemyId::Beast,50,1,3,9,weak));
  assert(finishPhase(s,3,weak) && s.phase==Phase::Camp);
  assert(s.participants==11 && s.fallen==8 && active(s)==3 && activePower(s)==25);
  assert(!joinReady(s,16,weak) && !joinReady(s,4,zero));
  assert(joinReady(s,4,weak) && s.participants==15 && activePower(s)==45);
  assert(joinReady(s,15,zero)); // Already joined slots retain frozen power.
  assert(s.power[2]==20 && s.power[3]==25);
  assert(finishPhase(s,0,weak) && s.phase==Phase::CampLost);
  assert(terminal(s) && !won(s) && s.fallen==15);
  for (unsigned i=0;i<slots;++i) assert(needsRecovery(s,i) && rewardQuarters(s,i)==1);

  // A reinforcement arriving exactly at the deadline can win camp defense.
  s=State{};
  assert(begin(s,EnemyId::Raiders,0,1,noPatrol,1,weak));
  assert(s.phase==Phase::Camp && s.participants==1);
  assert(!finishPhase(s,2,zero) && s.participants==1);
  assert(finishPhase(s,2,strong) && s.phase==Phase::CampWon);
  assert(won(s) && rewardQuarters(s,0)==4 && rewardQuarters(s,1)==4);
  assert(!rewardQuarters(s,2) && !needsRecovery(s,0));

  // Failed patrol recovers even when the camp subsequently wins.
  s=State{};
  assert(begin(s,EnemyId::Raiders,0,1,1,3,weak));
  assert(finishPhase(s,1,weak) && s.phase==Phase::Camp);
  assert(finishPhase(s,4,strong) && s.phase==Phase::CampWon);
  assert(needsRecovery(s,1) && !needsRecovery(s,0) && rewardQuarters(s,1)==4);

  // No healthy defenders means immediate loss, with or without a patrol.
  s=State{};
  assert(begin(s,EnemyId::Raiders,0,1,noPatrol,0,zero));
  assert(s.phase==Phase::CampLost && terminal(s) && !rewardQuarters(s,0));
  s=State{};
  assert(begin(s,EnemyId::Raiders,0,1,2,4,weak));
  assert(finishPhase(s,4,weak) && s.phase==Phase::CampLost && needsRecovery(s,2));

  // Readiness and the single die affect only the player side. Threshold ties win.
  const uint16_t edge[slots]={46,0,0,0};
  s=State{}; assert(begin(s,EnemyId::Raiders,0,6,0,1,edge));
  assert(!interceptionWon(s));
  assert(finishPhase(s,0,edge) && s.phase==Phase::CampLost);
  s=State{}; assert(begin(s,EnemyId::Raiders,0,6,noPatrol,1,edge));
  assert(finishPhase(s,0,edge) && s.phase==Phase::CampLost);
  s=State{}; assert(begin(s,EnemyId::Raiders,30,6,0,1,edge));
  assert(interceptionWon(s) && finishPhase(s,0,edge) && won(s));
  s=State{}; assert(begin(s,EnemyId::Raiders,30,6,noPatrol,1,edge));
  assert(finishPhase(s,0,edge) && won(s));

  // Snapshot validation rejects corrupted or invented save fields.
  State bad=s; bad.enemyPower++; assert(!valid(bad) && !finishPhase(bad,0,edge));
  bad=s; bad.die=0; assert(!valid(bad));
  bad=s; bad.readiness=101; assert(!valid(bad));
  bad=s; bad.patrol=4; assert(!valid(bad));
  bad=s; bad.participants=16; assert(!valid(bad));
  bad=s; bad.fallen=2; assert(!valid(bad));
  bad=s; bad.power[1]=1; assert(!valid(bad));
  bad=s; bad.phase=Phase::Intercept; assert(!valid(bad));
  bad=s; bad.phase=Phase(255); assert(!valid(bad));
  bad=State{}; bad.die=1; assert(!valid(bad));
  bad=State{}; bad.power[0]=1; assert(!valid(bad));

  // Exercise every slot, readiness, die and arrival mask across boundaries.
  for (unsigned p=0;p<slots;++p) for (unsigned d=1;d<=6;++d)
    for (unsigned r=0;r<=100;r+=5) for (unsigned mask=0;mask<=allSlots;++mask) {
      if (!(mask & slotBit(p))) continue;
      State fight;
      assert(begin(fight,EnemyId::Marauders,r,d,uint8_t(p),uint8_t(mask),weak));
      assert(valid(fight) && fight.enemyPower==90);
      assert(finishPhase(fight,uint8_t(mask),weak) && valid(fight));
      if (fight.phase==Phase::Camp) {
        assert(joinReady(fight,allSlots,weak));
        assert(finishPhase(fight,allSlots,weak) && valid(fight));
      }
      assert(terminal(fight));
      for (unsigned i=0;i<slots;++i)
        assert(bool(rewardQuarters(fight,i))==bool(fight.participants & slotBit(i)));
    }
}
