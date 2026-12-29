#include "living_encounters.h"
#include <assert.h>
#include <stdint.h>

using namespace living_encounters;

static bool same(const State &a, const State &b) {
  return a.random == b.random && a.delay == b.delay && a.serial == b.serial &&
         a.id == b.id && a.phase == b.phase && a.recipients == b.recipients;
}
static State pending(Id id) {
  State s = initialize(123);
  s.serial = 42; s.delay = 0; s.id = id; s.phase = Phase::Pending;
  assert(valid(s));
  return s;
}
int main() {
  State a = initialize(1), b = initialize(1);
  assert(valid(a) && same(a,b) && a.delay >= minDelay && a.delay <= maxDelay);
  assert(valid(initialize(0)) && !blocksActions(a));
  assert(!valid(State{}) && blocksActions(State{}));
  State bad = a;
  bad.random = 0; assert(!valid(bad));
  bad = a; bad.delay = maxDelay + 1; assert(!valid(bad));
  bad = a; bad.recipients = 16; assert(!valid(bad));
  bad = a; bad.id = Id::Visitors; assert(!valid(bad));
  bad = a; bad.phase = Phase(99); assert(!valid(bad));
  bad = pending(Id::Visitors); bad.serial = 0; assert(!valid(bad));
  bad = pending(Id::Visitors); bad.delay = 1; assert(!valid(bad));
  bad = pending(Id::Visitors); bad.recipients = 1; assert(!valid(bad));
  bad = pending(Id::Visitors); bad.id = Id(0xffff); assert(!valid(bad));
  bad = pending(Id::Visitors); bad.phase = Phase::Hostile; assert(!valid(bad));
  bad = pending(Id::Raiders); bad.phase = Phase::Welcome;
  bad.recipients = 1; assert(!valid(bad));
  bad = pending(Id::Visitors); bad.phase = Phase::Welcome;
  assert(!valid(bad)); bad.recipients = 3; assert(!valid(bad));
  bad.recipients = 8; assert(valid(bad));
  assert(!advance(bad, UINT64_MAX, false, false, 0));
  assert(!acknowledge(bad,42,1,false) && !finishFriendly(bad,41).quarters);
  assert(!finishHostile(bad,42));

  State original = a;
  assert(!advance(a,UINT64_MAX,true,false,0) && same(a,original));
  assert(!advance(a,UINT64_MAX,false,false,8) && same(a,original));
  assert(!advance(a,a.delay-1,false,false,0) && a.delay == 1);
  assert(!advance(a,1,false,true,0) && a.delay == 0 && !blocksActions(a));
  assert(advance(a,0,false,false,0) && valid(a) && blocksActions(a));
  assert(a.serial == 1 && !a.delay);
  original = a;
  assert(!advance(a,UINT64_MAX,false,false,7) && same(a,original));
  assert(!acknowledge(a,0,1,false) && !acknowledge(a,1,0,false));
  assert(!acknowledge(a,1,16,false) && !acknowledge(a,1,1,true));
  assert(same(a,original));
  assert(advance(b,UINT64_MAX,false,false,0) && same(a,b));
  // A restored pending snapshot cannot reroll or expire.
  State restored = a;
  assert(!advance(restored,UINT64_MAX,false,false,7) && same(restored,a));
  assert(acknowledge(restored,1,15,false));
  assert(acknowledge(a,1,15,false) && same(restored,a));

  const Id friendly[] = {Id::Visitors,Id::Recruits,Id::Discovery,
                         Id::Shrine,Id::Storyteller,Id::Feast};
  for (Id id : friendly) {
    State s = pending(id);
    assert(acknowledge(s,42,10,false) && s.phase == Phase::Welcome && valid(s));
    bool single = id == Id::Visitors || id == Id::Discovery || id == Id::Storyteller;
    assert(single ? (s.recipients == 2 || s.recipients == 8) : s.recipients == 10);
    State saved = s;
    assert(!finishFriendly(s,41).quarters && same(s,saved));
    Award award = finishFriendly(s,42);
    assert(award.id == id && award.serial == 42 && award.recipients == saved.recipients);
    assert(award.quarters == lookup(id).quarters && award.quarters > 0);
    assert(valid(s) && !blocksActions(s) && s.delay >= minDelay && s.delay <= maxDelay);
    saved = s;
    assert(!finishFriendly(s,42).quarters && same(s,saved));
    assert(advance(s,UINT64_MAX,false,false,0) && s.serial == 43);
    assert(!finishFriendly(s,42).quarters);
  }
  const Id hostile[] = {Id::Raiders,Id::Beast,Id::Marauders,
                        Id::AshWyrm,Id::IronColossus,Id::MoonStag};
  const uint16_t powers[] = {55,70,90,110,145,175};
  const living_legendary::EnemyId enemies[] = {
    living_legendary::EnemyId::Raiders, living_legendary::EnemyId::Beast,
    living_legendary::EnemyId::Marauders, living_legendary::EnemyId::AshWyrm,
    living_legendary::EnemyId::IronColossus, living_legendary::EnemyId::MoonStag
  };
  for (unsigned i=0;i<6;++i) {
    State s = pending(hostile[i]);
    assert(lookup(s.id).enemyPower == powers[i]);
    assert(enemyId(s.id) == enemies[i]);
    assert(lookup(s.id).trophyBit == (i<3 ? 0 : 1u << (i-3)));
    assert(acknowledge(s,42,1,false) && s.phase == Phase::Hostile && valid(s));
    assert(!finishFriendly(s,42).quarters && !finishHostile(s,41));
    assert(finishHostile(s,42) && valid(s) && !blocksActions(s));
    assert(!finishHostile(s,42));
  }
  State exhausted = initialize(1);
  exhausted.serial = UINT32_MAX;
  assert(!advance(exhausted,UINT64_MAX,false,false,0) && !exhausted.delay);
  assert(lookup(Id::None).kind == Kind::None && lookup(Id(0xffff)).kind == Kind::None);
  assert(draw(exhausted,0) == 0);
  bad = State{}; assert(draw(bad,7) == 0);

  // Deterministic long-run sampling checks weights, rare unlocks, and no stacking.
  unsigned friends=0, legends=0, seen=0;
  State sim = initialize(987654321), replay = sim;
  for (unsigned i=0;i<20000;++i) {
    assert(advance(sim,UINT64_MAX,false,false,7));
    assert(advance(replay,UINT64_MAX,false,false,7) && same(sim,replay));
    Entry e = lookup(sim.id);
    friends += e.kind == Kind::Friendly;
    legends += !!e.trophyBit;
    seen |= e.trophyBit;
    assert(acknowledge(sim,sim.serial,15,false));
    assert(acknowledge(replay,replay.serial,15,false));
    if (e.kind == Kind::Friendly) {
      assert(finishFriendly(sim,sim.serial).quarters);
      assert(finishFriendly(replay,replay.serial).quarters);
    } else {
      assert(finishHostile(sim,sim.serial));
      assert(finishHostile(replay,replay.serial));
    }
    assert(same(sim,replay));
  }
  assert(friends > 7500 && friends < 8500 && legends > 850 && legends < 1150 && seen == 7);
  for (unsigned mask=0;mask<=7;++mask) {
    State s = initialize(12345);
    for (unsigned i=0;i<1000;++i) {
      assert(advance(s,UINT64_MAX,false,false,uint8_t(mask)));
      assert(!(lookup(s.id).trophyBit & ~mask));
      assert(acknowledge(s,s.serial,1,false));
      if (s.phase == Phase::Welcome) assert(finishFriendly(s,s.serial).quarters);
      else assert(finishHostile(s,s.serial));
    }
  }
}
