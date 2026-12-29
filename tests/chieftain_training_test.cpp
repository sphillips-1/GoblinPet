#include "chieftain_training.h"
#include "chieftain_equipment.h"
#include <assert.h>
#include <map>
#include <string>
#include <vector>
#include <stdio.h>

using namespace chieftain;
using Bytes = std::vector<uint8_t>;
struct PowerLoss {};
struct Memory : Store {
  std::map<std::string, Bytes> data;
  bool trainingOnly = false, failWrite = false, failVerify = false, cut = false;
  bool writeHappened = false;
  int writes = 0;
  const char *failRead = nullptr;
  Read read(const char *k, uint8_t *p, size_t cap, size_t &n) override {
    if ((failRead && !strcmp(k, failRead)) ||
        (failVerify && writeHappened && !strcmp(k, key))) return Read::Error;
    auto it = data.find(k);
    if (it == data.end()) return Read::Missing;
    n = it->second.size();
    if (n > cap) return Read::Error;
    memcpy(p, it->second.data(), n);
    return Read::Found;
  }
  bool write(const char *k, const uint8_t *p, size_t n) override {
    assert(trainingOnly ? !strcmp(k, key) :
      (!strcmp(k, "mig-a") || !strcmp(k, "mig-b") || !strcmp(k, "mig-j") || !strcmp(k, "tribe3")));
    if (failWrite) return false;
    ++writes; data[k] = Bytes(p, p + n); writeHappened = true;
    if (cut) throw PowerLoss{};
    return true;
  }
};
Memory fixture(uint8_t seat, bool active = false, bool migrate = true) {
  tribe::Save s;
  s.leader = seat; s.format = 2; s.gold = 999; s.revision = 123;
  for (int i = 0; i < tribe::slots; ++i)
    s.scouts[i] = (40 + i % tribe::bosses[i].classCount) | (i % 3 == 0 ? tribe::lost : 0);
  if (active) s.phase = tribe::Journey;
  s.checksum = s.digest();
  auto p = reinterpret_cast<const uint8_t *>(&s);
  Memory m;
  m.data["a"] = Bytes(p, p + sizeof s);
  m.data["danger1"] = {7}; m.data["wifi"] = {2}; m.data["cyd-ota"] = {1};
  if (migrate) assert(save_migration::run(m, seat) == save_migration::Result::Migrated);
  m.trainingOnly = true; m.writes = 0; m.writeHappened = false;
  return m;
}
void untouched(const Memory &m, const std::map<std::string, Bytes> &original) {
  for (const auto &entry : original) assert(m.data.at(entry.first) == entry.second);
}
uint32_t origin(const Memory &m) {
  const auto &archive = m.data.at(save_migration::destinationKey);
  return save_migration::get32(archive.data() + archive.size() - 4);
}
void putV4(Memory &m, uint8_t seat, const State &state) {
  Bytes bytes(recordSize);
  encode(state, seat, origin(m), bytes.data());
  m.data[key] = bytes;
}
// Actual v1 bytes, not a v2 record relabeled after encoding.
Bytes v1(const Memory &m, uint8_t seat, const State &s) {
  Bytes bytes(legacyRecordSize);
  memcpy(bytes.data(), "GVC1", 4);
  save_migration::put16(bytes.data()+4, 1);
  bytes[6]=seat; bytes[7]=uint8_t(s.activity);
  save_migration::put32(bytes.data()+8, origin(m));
  put64(bytes.data()+12,s.practice);
  save_migration::put32(bytes.data()+20,s.duration);
  save_migration::put32(bytes.data()+24,s.remaining);
  put64(bytes.data()+28,s.anchor);
  save_migration::seal(bytes.data(),bytes.size());
  return bytes;
}
Memory emptyFixture(uint8_t seat) {
  Memory m;
  tribe::Save s; s.leader=seat; s.checksum=s.digest();
  auto p=reinterpret_cast<const uint8_t *>(&s);
  m.data["a"]=Bytes(p,p+sizeof s);
  assert(save_migration::run(m,seat)==save_migration::Result::Migrated);
  m.trainingOnly=true;
  return m;
}
void mentoringTests() {
  for (uint8_t seat : {1,2}) {
    Memory m=fixture(seat); auto before=m.data;
    // Existing in-flight v1 personal session is upgraded without resetting
    // either prior earned practice or the activity timer.
    State old; old.practice=12; old.activity=Activity::Training;
    old.duration=100; old.remaining=80; old.anchor=2000;
    m.data[key]=v1(m,seat,old);
    Session s(m);
    assert(s.open(seat,true,0,2020));
    assert(m.data[key].size()==circleRecordSize && s.current().practice==12);
    assert(s.current().remaining==60 && s.current().mentoring==0);
    assert(s.followerCount()==43 && s.occupied(0) && !s.occupied(2));
    assert(!s.presentFollower(-1) && !s.presentFollower(tribe::slots));
    assert(!s.occupied(-1) && !s.occupied(tribe::slots+1));
    assert(s.start(60,true,0,2020,Activity::Mentoring)==Outcome::Rejected);
    assert(s.checkpoint(60,2080)==Outcome::Completed);
    assert(s.current().practice==13 && s.current().leaderPractice()==13);
    assert(!s.occupied(0) && s.followerPractice(1)==0);
    assert(s.start(60,true,60,2080,Activity::Idle)==Outcome::Rejected);
    assert(s.start(60,false,60,2080,Activity::Mentoring)==Outcome::Rejected);
    assert(s.start(60,true,60,2080,Activity::Mentoring)==Outcome::Saved);
    assert(s.current().mentoringBusy() && s.occupied(0));
    for (int i=0; i<tribe::slots; ++i) {
      assert(s.presentFollower(i)==(i%3!=0));
      assert(s.occupied(i+1)==(i%3!=0));
    }
    assert(s.start(60,true,61,2081)==Outcome::Rejected);
    assert(s.start(60,true,61,2081,Activity::Mentoring)==Outcome::Rejected);
    assert(s.checkpoint(80,2100)==Outcome::Saved && s.current().progress()==33);
    Session reboot(m);
    assert(reboot.open(seat,true,10,2110) && reboot.current().remaining==30);
    assert(reboot.cancel(20)==Outcome::Saved && reboot.current().mentoring==0);
    assert(reboot.start(60,true,20,2120,Activity::Mentoring)==Outcome::Saved);
    assert(reboot.cancel(80)==Outcome::Completed);
    assert(reboot.current().practice==13 && reboot.current().mentoring==1);
    assert(reboot.current().leaderPractice()==14 && !reboot.occupied(0));
    for (int i=0;i<tribe::slots;++i) {
      assert(reboot.followerPractice(i)==uint64_t(i%3!=0));
      assert(!reboot.occupied(i+1));
    }
    Session again(m);
    assert(again.open(seat,true,1,9999) && again.current().mentoring==1);
    assert(again.start(60,true,1,9999,Activity::Mentoring)==Outcome::Saved);
    // After the award write but before the read-back, recover once.
    m.writeHappened=false; m.failVerify=true;
    assert(again.checkpoint(61,10059)==Outcome::StorageError && !again.ready());
    m.failVerify=false;
    assert(again.open(seat,true,0,11000) && again.current().mentoring==2);
    assert(again.followerPractice(1)==2 && again.followerPractice(0)==0);
    assert(!again.occupied(0));
    untouched(m,before);
  }
  // Empty cohort cannot start or recover a fabricated mentoring session.
  Memory empty=emptyFixture(1); Session noFollowers(empty);
  assert(noFollowers.open(1,true,0,0,true) && !noFollowers.followerCount());
  assert(noFollowers.start(60,true,0,0,Activity::Mentoring)==Outcome::Rejected);
  State impossible; impossible.mentoring=1;
  putV4(empty,1,impossible);
  assert(!noFollowers.open(1,true,0));
  impossible.mentoring=0; impossible.activity=Activity::Mentoring;
  impossible.duration=impossible.remaining=60;
  putV4(empty,1,impossible);
  assert(!noFollowers.open(1,true,0));

  // Power loss during in-place upgrade, before/after durable replacement.
  for (bool cut : {false,true}) {
    Memory m=fixture(2);
    State old; old.practice=7; old.activity=Activity::Training;
    old.duration=old.remaining=60; old.anchor=1000;
    m.data[key]=v1(m,2,old); m.cut=cut; m.failWrite=!cut;
    Session s(m);
    try { assert(!s.open(2,true,0,1010) && !s.ready()); assert(!cut); }
    catch (const PowerLoss &) { assert(cut); }
    m.cut=m.failWrite=false;
    Session reboot(m);
    assert(reboot.open(2,true,0,1020) && reboot.current().practice==7);
    assert(reboot.current().remaining==40 && reboot.current().mentoring==0);
    assert(reboot.checkpoint(40,1060)==Outcome::Completed);
    assert(reboot.current().practice==8);
  }
  // Mentoring timer with delayed UTC, checkpoint, interrupted completion,
  // and long powered-off intervals must not award repeatedly.
  Memory m=fixture(1); Session first(m);
  assert(first.open(1,true,0,0,true));
  assert(first.start(120,true,0,5000,Activity::Mentoring)==Outcome::Saved);
  Session late(m);
  assert(late.open(1,true,100) && late.current().remaining==120);
  assert(late.checkpoint(110)==Outcome::Saved);
  assert(late.synchronize(120,5040)==Outcome::Saved && late.current().remaining==80);
  assert(late.synchronize(121,5041)==Outcome::Rejected);
  m.cut=true;
  try { late.checkpoint(200,5120); assert(false); } catch (const PowerLoss &) {}
  m.cut=false;
  Session recovered(m);
  assert(recovered.open(1,true,0,9999));
  assert(recovered.current().mentoring==1 && recovered.followerPractice(1)==1);
  assert(!recovered.current().busy());
  assert(recovered.start(60,true,0,9999,Activity::Mentoring)==Outcome::Saved);
  Session elapsed(m);
  assert(elapsed.open(1,true,0,20000) && elapsed.current().mentoring==2);

  // Corrupt/unknown old-version activity must never upgrade.
  State old; old.activity=Activity::Mentoring; old.duration=old.remaining=60;
  m.data[key]=v1(m,1,old);
  auto bad=m.data[key]; int writes=m.writes;
  assert(!elapsed.open(1,true,0) && m.data[key]==bad && m.writes==writes);
  // Separate counters saturate safely; leader total cannot wrap.
  State high; high.practice=UINT64_MAX; high.mentoring=UINT64_MAX-1;
  high.activity=Activity::Mentoring; high.duration=high.remaining=1;
  assert(advance(high,1) && high.mentoring==UINT64_MAX && high.leaderPractice()==UINT64_MAX);
}
Bytes v2(const Memory &m, uint8_t seat, const State &s) {
  auto bytes = v1(m, seat, s);
  bytes.resize(mentoringRecordSize);
  memcpy(bytes.data(), "GVC2", 4);
  save_migration::put16(bytes.data()+4, 2);
  put64(bytes.data()+36,s.mentoring);
  save_migration::seal(bytes.data(),bytes.size());
  return bytes;
}
void combatTests() {
  using save_migration::seal;
  // Fixed enemy table; different rosters and progression modify only the player.
  for (bool group : {false,true}) for (unsigned skulls=1;skulls<=3;++skulls) {
    auto beginner=rollCombat(group,skulls,1,0,0,10);
    auto veteran=rollCombat(group,skulls,6,100,100,65);
    assert(beginner.enemy==veteran.enemy && beginner.player<veteran.player);
    assert(beginner.valid() && veteran.valid() && !beginner.empty());
    assert(fightSeconds(group,skulls)>0 && recoverySeconds(group)>0);
    for (const auto &combat : {beginner,veteran}) {
      auto begin=health(combat,0), end=health(combat,100), clamped=health(combat,101);
      assert(begin.player==100 && begin.enemy==100);
      assert(end.player==clamped.player && end.enemy==clamped.enemy);
      assert(combat.won() ? end.enemy==0 && end.player>0 : end.player==0 && end.enemy>0);
      for (unsigned percent=1;percent<=100;++percent) {
        auto h=health(combat,percent), before=health(combat,percent-1);
        assert(h.player<=before.player && h.enemy<=before.enemy);
      }
    }
  }
  assert(playerPower(0,0,0)==playerPower(0,100,0));
  assert(playerPower(0,0,65)>playerPower(0,0,1));
  assert(playerPower(UINT64_MAX,UINT64_MAX,65)<UINT16_MAX);
  assert(combatPractice(1,3)==1 && combatPractice(4,8)==3);
  assert(combatPractice(UINT64_MAX,UINT64_MAX)==UINT64_MAX/2);
  assert(combatReward({10,12,1,2})==4 && combatReward({10,23,3,6})==1);

  for (uint8_t seat : {1,2}) {
    Memory m=fixture(seat); auto original=m.data;
    State old; old.practice=17; old.mentoring=8;
    old.activity=Activity::Mentoring; old.remaining=40; old.duration=60; old.anchor=1000;
    m.data[key]=v2(m,seat,old);
    Session s(m);
    assert(s.open(seat,true,0,1010) && m.data[key].size()==circleRecordSize);
    assert(s.current().practice==17 && s.current().mentoring==8 &&
           s.current().remaining==30 && s.current().duelCredit==0 && s.current().warCredit==0);
    assert(s.startCombat(false,1,6,true,0,1010)==Outcome::Rejected);
    assert(s.checkpoint(30,1040)==Outcome::Completed);
    assert(s.current().mentoring==9);
    const auto power=playerPower(s.current().leaderPractice(),s.current().cohortPractice(),0);
    assert(s.startCombat(false,0,6,true,30,1040)==Outcome::Rejected);
    assert(s.startCombat(false,4,6,true,30,1040)==Outcome::Rejected);
    assert(s.startCombat(false,1,0,true,30,1040)==Outcome::Rejected);
    assert(s.startCombat(false,1,7,true,30,1040)==Outcome::Rejected);
    assert(s.startCombat(false,1,6,false,30,1040)==Outcome::Rejected);
    assert(s.startCombat(false,1,6,true,29,1040)==Outcome::Rejected);
    assert(s.startCombat(false,1,6,true,30,1040)==Outcome::Saved);
    assert(s.current().combat.player==power && s.current().combat.die==6 &&
           s.current().combat.enemy==fixedEnemy(false,1));
    assert(s.current().battling() && s.current().combatBusy() && s.occupied(0) && !s.occupied(2));
    assert(s.cancel(31)==Outcome::Rejected && s.start(60,true,31)==Outcome::Rejected);
    assert(s.startCombat(true,1,6,true,31)==Outcome::Rejected);
    assert(s.checkpoint(40,1050)==Outcome::Saved); // same path used by OTA
    Session reboot(m);
    assert(reboot.open(seat,true,0,1060) && reboot.current().remaining==40);
    assert(reboot.current().combat.player==power && reboot.current().combat.die==6);
    // Failure after durable award, before verification: reopen once.
    m.writeHappened=false; m.failVerify=true;
    assert(reboot.checkpoint(40,1100)==Outcome::StorageError && !reboot.ready());
    m.failVerify=false;
    assert(reboot.open(seat,true,0,1110) && reboot.current().duelCredit==4 &&
           reboot.current().lastResult==CombatResult::DuelWon && !reboot.current().busy());
    assert(reboot.current().leaderPractice()==27 && reboot.current().cohortPractice()==9);
    assert(reboot.startCombat(true,2,6,true,0,1110)==Outcome::Saved);
    assert(reboot.current().combat.won() && reboot.current().groupBusy());
    for (int i=0;i<tribe::slots;++i) assert(reboot.occupied(i+1)==(i%3!=0));
    assert(reboot.checkpoint(180,1290)==Outcome::Completed);
    assert(reboot.current().warCredit==8 && reboot.current().lastResult==CombatResult::WarWon);
    assert(reboot.current().cohortPractice()==11 && reboot.followerPractice(1)==11 && reboot.followerPractice(0)==0);
    assert(reboot.current().leaderPractice()==29 && !reboot.occupied(2));
    untouched(m,original);
  }
  // Losing duel and losing group: no cancellation, reward exactly once at
  // battle->recovery, no roster mutation and no reward on recovery->idle.
  for (bool group : {false,true}) {
    Memory m=fixture(1); auto original=m.data;
    Session s(m); assert(s.open(1,true,0,0,true));
    assert(s.startCombat(group,3,1,true,0,5000)==Outcome::Saved);
    assert(!s.current().combat.won());
    unsigned duration=s.current().duration;
    m.cut=true;
    try { s.checkpoint(duration,5000+duration); assert(false); } catch (const PowerLoss &) {}
    m.cut=false;
    Session reboot(m);
    assert(reboot.open(1,true,0,5000+duration+5));
    assert(reboot.current().recovering() && reboot.current().remaining==recoverySeconds(group)-5);
    assert(reboot.current().lastResult==(group?CombatResult::WarLost:CombatResult::DuelLost));
    assert(reboot.current().warCredit==unsigned(group) && reboot.current().duelCredit==unsigned(!group));
    assert(reboot.occupied(0) && reboot.occupied(2)==group);
    assert(reboot.cancel(0)==Outcome::Rejected && reboot.startCombat(group,1,6,true,0)==Outcome::Rejected);
    assert(reboot.checkpoint(5,5000+duration+10)==Outcome::Saved);
    Session offline(m);
    assert(offline.open(1,true,0,10000) && !offline.current().busy());
    assert(offline.current().warCredit==unsigned(group) && offline.current().duelCredit==unsigned(!group));
    assert(offline.current().combat.empty());
    untouched(m,original);
  }
  // Delayed trusted clock spans battle and recovery without double-credit or
  // skipping recovery when no elapsed time is proven.
  Memory m=fixture(2); Session s(m);
  assert(s.open(2,true,0,0,true));
  assert(s.startCombat(true,3,1,true,0,1000)==Outcome::Saved);
  Session late(m); assert(late.open(2,true,0));
  assert(late.checkpoint(280)==Outcome::Completed && late.current().recovering());
  assert(late.current().remaining==170 && late.current().warCredit==1);
  assert(late.synchronize(290,1400)==Outcome::Saved);
  assert(late.current().remaining==50 && late.current().warCredit==1);
  assert(late.checkpoint(340,1450)==Outcome::Completed && !late.current().busy());
  assert(late.current().warCredit==1);
  assert(late.startCombat(true,3,1,true,340,1450)==Outcome::Saved);
  Session across(m); assert(across.open(2,true,0,9999) && !across.current().busy());
  assert(across.current().warCredit==2 && across.current().lastResult==CombatResult::WarLost);

  // True GVC2 bytes survive a cut at the upgrade write; no reset or reroll.
  for (bool after : {false,true}) {
    Memory m=fixture(2); State before;
    before.practice=5; before.mentoring=3; before.activity=Activity::Mentoring;
    before.duration=before.remaining=60; before.anchor=1000;
    m.data[key]=v2(m,2,before);
    m.cut=after; m.failWrite=!after;
    Session s(m);
    try { assert(!s.open(2,true,0,1010) && !after); }
    catch(const PowerLoss &) { assert(after); }
    m.cut=m.failWrite=false;
    Session resumed(m); assert(resumed.open(2,true,0,1020));
    assert(resumed.current().remaining==40 && resumed.current().practice==5 && resumed.current().mentoring==3);
    assert(resumed.checkpoint(40,1060)==Outcome::Completed && resumed.current().mentoring==4);
  }
  // Start interruption: stored single roll if the write committed; otherwise idle.
  for (bool after : {false,true}) {
    Memory m=fixture(1); Session s(m); assert(s.open(1,true,0,0,true));
    m.cut=after; m.failWrite=!after;
    try { assert(s.startCombat(false,1,5,true,0,1000)==Outcome::StorageError && !after); }
    catch(const PowerLoss &) { assert(after); }
    m.cut=m.failWrite=false;
    Session resumed(m); assert(resumed.open(1,true,0,1000));
    assert(resumed.current().battling()==after && resumed.current().combat.die==(after?5:0));
  }
  Memory empty=emptyFixture(1); Session alone(empty);
  assert(alone.open(1,true,0,0,true));
  assert(alone.startCombat(true,1,6,true,0)==Outcome::Rejected);
  assert(alone.startCombat(false,1,6,true,0)==Outcome::Saved);
  assert(alone.checkpoint(60)==Outcome::Completed);
  State forged; forged.warCredit=1;
  putV4(empty,1,forged);
  assert(!alone.open(1,true,0));
  // Reject forged v3 metadata even with a valid CRC.
  Memory check=fixture(1); Session cs(check);
  assert(cs.open(1,true,0,0,true) && cs.startCombat(false,1,6,true,0)==Outcome::Saved);
  Bytes valid(recordSize); encode(cs.current(),1,origin(check),valid.data()); State decoded;
  for (int offset : {60,62,64,65,66,67}) {
    auto bad=valid;
    bad[offset]=offset==60||offset==62?0:255;
    seal(bad.data(),bad.size());
    assert(!decode(bad.data(),bad.size(),1,origin(check),decoded));
  }
  forged=cs.current(); forged.lastResult=CombatResult::DuelWon;
  encode(forged,1,origin(check),valid.data());
  assert(!decode(valid.data(),valid.size(),1,origin(check),decoded));
  forged=cs.current(); forged.activity=Activity::DuelRecovery; forged.duelCredit=1;
  forged.lastResult=CombatResult::DuelLost;
  encode(forged,1,origin(check),valid.data());
  assert(!decode(valid.data(),valid.size(),1,origin(check),decoded));
  forged=State{}; forged.combat=rollCombat(false,1,1,0,0,0);
  encode(forged,1,origin(check),valid.data());
  assert(!decode(valid.data(),valid.size(),1,origin(check),decoded));
  forged=State{}; forged.lastResult=CombatResult::DuelWon;
  encode(forged,1,origin(check),valid.data());
  assert(!decode(valid.data(),valid.size(),1,origin(check),decoded));
  forged.lastResult=CombatResult::WarLost;
  encode(forged,1,origin(check),valid.data());
  assert(!decode(valid.data(),valid.size(),1,origin(check),decoded));
}
void equipmentIntegration() {
  for(uint8_t seat:{1,2}) {
    Memory m=fixture(seat); auto original=m.data;
    Session s(m); assert(s.open(seat,true,0,1000,true));
    uint64_t mono=0;
    auto tier=[&]{ return equipment(s.current().leaderPractice()); };
    assert(tier()==Equipment::Original);
    assert(s.start(60,true,mono,1000)==Outcome::Saved);
    assert(s.cancel(++mono)==Outcome::Saved && tier()==Equipment::Original);
    auto practice=[&](Activity activity){
      assert(s.start(1,true,mono,1000+mono,activity)==Outcome::Saved);
      ++mono;
      assert(s.checkpoint(mono,1000+mono)==Outcome::Completed);
    };
    practice(Activity::Training);
    assert(tier()==Equipment::Bronze);
    practice(Activity::Mentoring);
    for(bool group:{false,true}) {
      assert(s.startCombat(group,1,6,true,mono,1000+mono)==Outcome::Saved);
      assert(s.current().combat.won());
      mono+=s.current().duration;
      assert(s.checkpoint(mono,1000+mono)==Outcome::Completed);
    }
    assert(s.current().leaderPractice()==4 && tier()==Equipment::Iron);
    for(int i=4;i<9;++i) practice(Activity::Training);
    assert(tier()==Equipment::Crown);
    for(int i=9;i<24;++i) practice(Activity::Training);
    assert(tier()==Equipment::Crown);
    assert(s.start(1,true,mono,1000+mono)==Outcome::Saved);
    m.cut=true;
    ++mono;
    try { s.checkpoint(mono,1000+mono); assert(false); } catch(const PowerLoss &) {}
    m.cut=false;
    Session reboot(m);
    assert(reboot.open(seat,true,0,1000+mono));
    assert(reboot.current().leaderPractice()==25 && !reboot.current().busy());
    const int writes=m.writes;
    assert(equipment(reboot.current().leaderPractice())==Equipment::Gold);
    assert(m.writes==writes); // presentation itself writes nothing
    assert(reboot.start(1,true,0,1000+mono)==Outcome::Saved);
    assert(reboot.checkpoint(1,1001+mono)==Outcome::Completed);
    assert(reboot.current().leaderPractice()==26 && equipment(reboot.current().leaderPractice())==Equipment::Gold);
    untouched(m,original);
  }
}
int main() {
  equipmentIntegration();
  mentoringTests();
  combatTests();
  for (uint8_t seat : {1, 2}) {
    Memory m = fixture(seat); auto before = m.data;
    Session s(m);
    assert(!s.ready() && s.start(60, true, 0) == Outcome::Rejected);
    assert(!s.open(seat, false, 0) && !m.writes);
    assert(!s.open(seat, true, 10, 1000) && !m.writes);
    assert(s.open(seat, true, 10, 1000, true) && s.ready());
    assert(s.current().practice == 0 && s.current().progress() == 0 && m.writes == 1);
    assert(s.start(0, true, 10) == Outcome::Rejected);
    assert(s.start(60, false, 10) == Outcome::Rejected);
    assert(s.start(60, true, 9) == Outcome::Rejected);
    assert(s.start(60, true, 10, 1000) == Outcome::Saved);
    assert(s.start(60, true, 11) == Outcome::Rejected);
    assert(s.checkpoint(9) == Outcome::Rejected && s.cancel(9) == Outcome::Rejected);
    assert(s.checkpoint(10, 1000) == Outcome::Unchanged && m.writes == 2);
    assert(s.checkpoint(30, 1020) == Outcome::Saved);
    assert(s.current().remaining == 40 && s.current().progress() == 33);
    assert(s.checkpoint(30, 1020) == Outcome::Unchanged);
    Session reboot(m);
    assert(reboot.open(seat, true, 0, 1030));
    assert(reboot.current().remaining == 30 && reboot.current().practice == 0);
    assert(reboot.checkpoint(30, 1060) == Outcome::Completed);
    assert(reboot.current().practice == 1 && reboot.current().activity == Activity::Idle);
    assert(reboot.checkpoint(31, 1061) == Outcome::Rejected && reboot.cancel(31) == Outcome::Rejected);
    Session idleBoot(m);
    assert(idleBoot.open(seat, true, 0, 2000) && idleBoot.current().practice == 1);
    assert(idleBoot.start(30, true, 5) == Outcome::Saved);
    assert(idleBoot.cancel(10) == Outcome::Saved && idleBoot.current().practice == 1);
    assert(idleBoot.start(30, true, 11) == Outcome::Saved);
    assert(idleBoot.cancel(41) == Outcome::Completed && idleBoot.current().practice == 2);
    untouched(m, before);
  }
  // No unverified migration, unsafe handoff, missing or changed legacy record, or wrong seat.
  Memory unmigrated = fixture(1, false, false);
  Session noMigration(unmigrated);
  assert(!noMigration.open(1, true, 0, 0, true) && !unmigrated.writes);
  Memory active = fixture(1, true); Session activeSession(active);
  assert(!activeSession.open(1, true, 0, 0, true) && !active.writes);
  Memory bad = fixture(2); Session invalid(bad);
  assert(!invalid.open(3, true, 0) && !invalid.open(1, true, 0) && !bad.writes);
  bad.data["mig-a"][6] ^= 1;
  assert(!invalid.open(2, true, 0) && !bad.writes);

  // Trusted wall time at both ends or same-boot monotonic time, never both.
  Memory clock = fixture(1); Session c(clock);
  assert(c.open(1, true, 0, 0, true) && c.start(100, true, 0, 2000) == Outcome::Saved);
  assert(c.checkpoint(20, 2020) == Outcome::Saved);
  Session offline(clock);
  assert(offline.open(1, true, 0, 0) && offline.current().remaining == 80);
  assert(offline.checkpoint(10, 4000) == Outcome::Saved && offline.current().remaining == 70);
  Session backward(clock);
  assert(backward.open(1, true, 0, 3000) && backward.current().remaining == 70 && !backward.current().anchor);
  assert(backward.checkpoint(10, 0) == Outcome::Saved && backward.current().remaining == 60);
  Session validLater(clock);
  assert(validLater.open(1, true, 0, 6000) && validLater.current().remaining == 60);
  assert(validLater.checkpoint(20, 6020) == Outcome::Saved);
  Session longOff(clock);
  assert(longOff.open(1, true, 0, 100000) && longOff.current().practice == 1);
  assert(longOff.current().activity == Activity::Idle);
  Session repeat(clock);
  assert(repeat.open(1, true, 0, 100001) && repeat.current().practice == 1);

  // Late SNTP synchronization credits offline time once, even after a
  // monotonic checkpoint in this boot.
  Memory delayed = fixture(1); Session firstDelayed(delayed);
  assert(firstDelayed.open(1, true, 0, 0, true));
  assert(firstDelayed.start(120, true, 0, 5000) == Outcome::Saved);
  Session late(delayed);
  assert(late.open(1, true, 100));
  assert(late.checkpoint(110) == Outcome::Saved);
  assert(late.synchronize(120, 5040) == Outcome::Saved);
  assert(late.current().remaining == 80);
  assert(late.synchronize(121, 5041) == Outcome::Rejected);
  assert(late.checkpoint(130, 5050) == Outcome::Saved && late.current().remaining == 70);
  assert(late.checkpoint(200, 5120) == Outcome::Completed && late.current().practice == 1);
  Memory reverse = fixture(2); Session beforeReverse(reverse);
  assert(beforeReverse.open(2, true, 0, 0, true));
  assert(beforeReverse.start(120, true, 0, 5000) == Outcome::Saved);
  Session backwards(reverse);
  assert(backwards.open(2, true, 100));
  assert(backwards.synchronize(110, 4990) == Outcome::Saved);
  assert(backwards.current().remaining == 110 && !backwards.current().anchor);

  // Power loss after durable initialization, start, checkpoint, completion, or cancel.
  for (int stage = 0; stage < 5; ++stage) {
    Memory m = fixture(2); auto original = m.data; Session s(m);
    if (stage > 0) assert(s.open(2, true, 0, 0, true));
    if (stage > 1) assert(s.start(100, true, 0, 5000) == Outcome::Saved);
    m.cut = true;
    try {
      if (stage == 0) s.open(2, true, 0, 0, true);
      if (stage == 1) s.start(100, true, 0, 5000);
      if (stage == 2) s.checkpoint(20, 5020);
      if (stage == 3) s.checkpoint(100, 5100);
      if (stage == 4) s.cancel(20);
      assert(false);
    } catch (const PowerLoss &) {}
    m.cut = false;
    Session reboot(m);
    assert(reboot.open(2, true, 0, stage == 2 ? 5020 : 5000));
    assert(reboot.current().practice == (stage == 3 ? 1u : 0u));
    assert(reboot.current().remaining == (stage == 1 ? 100u : stage == 2 ? 80u : 0u));
    untouched(m, original);
  }
  // Failed writes and failed read-back: never continue from stale RAM.
  Memory f = fixture(1); Session failure(f);
  f.failWrite = true;
  assert(!failure.open(1, true, 0, 0, true) && !failure.ready());
  f.failWrite = false;
  assert(failure.open(1, true, 0, 0, true));
  f.failWrite = true;
  assert(failure.start(10, true, 0, 1000) == Outcome::StorageError && !failure.ready());
  assert(failure.checkpoint(10) == Outcome::Rejected);
  f.failWrite = false;
  assert(failure.open(1, true, 0));
  assert(failure.start(10, true, 0, 1000) == Outcome::Saved);
  f.writeHappened = false; f.failVerify = true;
  assert(failure.checkpoint(10, 1010) == Outcome::StorageError && !failure.ready());
  f.failVerify = false;
  assert(failure.open(1, true, 0, 1010) && failure.current().practice == 1);
  f.failRead = key;
  assert(!failure.open(1, true, 0) && !failure.ready());
  f.failRead = nullptr;

  // Codec rejects corruption, incompatible versions, cross-seat/source data and impossible state.
  Memory m = fixture(1); Session s(m);
  assert(s.open(1, true, 0, 0, true));
  Bytes initial(recordSize); encode(s.current(),1,origin(m),initial.data()); State decoded;
  assert(decode(initial.data(), initial.size(), 1, origin(m), decoded));
  assert(!decode(initial.data(), initial.size() - 1, 1, origin(m), decoded));
  assert(!decode(initial.data(), initial.size(), 2, origin(m), decoded));
  assert(!decode(initial.data(), initial.size(), 1, origin(m) ^ 1, decoded));
  for (size_t offset : {0u, 4u, 7u, 20u, 24u, 28u}) {
    auto broken = initial; broken[offset] = 255;
    save_migration::seal(broken.data(), broken.size());
    assert(!decode(broken.data(), broken.size(), 1, origin(m), decoded));
  }
  auto corrupt = initial; corrupt.back() ^= 1;
  m.data[key] = corrupt;
  assert(!s.open(1, true, 0) && m.data[key] == corrupt);
  corrupt = initial; corrupt.push_back(0); m.data[key] = corrupt;
  assert(!s.open(1, true, 0));
  State impossible; impossible.activity = Activity::Training;
  encode(impossible, 1, origin(m), initial.data());
  assert(!decode(initial.data(), initial.size(), 1, origin(m), decoded));
  impossible.duration = 3; impossible.remaining = 4;
  encode(impossible, 1, origin(m), initial.data());
  assert(!decode(initial.data(), initial.size(), 1, origin(m), decoded));
  // Long progression never resets from an ordinary visual milestone or overflows.
  State high; high.practice = UINT64_MAX - 1;
  encode(high, 1, origin(m), initial.data()); m.data[key] = initial;
  assert(s.open(1, true, 0) && s.start(1, true, 0) == Outcome::Saved);
  assert(s.checkpoint(1) == Outcome::Completed && s.current().practice == UINT64_MAX);
  assert(s.start(1, true, 1) == Outcome::Saved);
  assert(s.checkpoint(2) == Outcome::Completed && s.current().practice == UINT64_MAX);
  assert(!advance(high, 10) && high.practice == UINT64_MAX - 1);
  // A missing progressed record does not initialize on ordinary boot.
  m.data.erase(key);
  int writes = m.writes;
  assert(!s.open(1, true, 0) && m.writes == writes);
  // Offline completion itself is a durable transaction, even if rebooted
  // after the write and before returning success to the game loop.
  Memory cutOffline = fixture(1); Session first(cutOffline);
  assert(first.open(1, true, 0, 0, true));
  assert(first.start(10, true, 1, 5000) == Outcome::Saved);
  cutOffline.cut = true;
  try {
    Session reboot(cutOffline);
    reboot.open(1, true, 0, 5010);
    assert(false);
  } catch (const PowerLoss &) {}
  cutOffline.cut = false;
  Session recovered(cutOffline);
  assert(recovered.open(1, true, 0, 9999) && recovered.current().practice == 1);
  puts("Chieftain training persistence fixtures passed");
}
