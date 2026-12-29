#include "chieftain_training.h"
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
using inner_circle::Archetype;
using Bytes = std::vector<uint8_t>;

// Simulate atomic NVS key replacement, including an ambiguous successful
// write followed by a power cut or failed readback.
struct Cut {};
struct Memory : Store {
  std::map<std::string, Bytes> data;
  int writes = 0, failWriteAt = -1, cutAfter = -1, failReadAfter = -1;
  Read read(const char *key, uint8_t *out, size_t cap, size_t &n) override {
    n = 0;
    if (failReadAfter >= 0 && writes >= failReadAfter && !strcmp(key, chieftain::key))
      return Read::Error;
    auto it = data.find(key);
    if (it == data.end()) return Read::Missing;
    n = it->second.size();
    if (n > cap) return Read::Error;
    memcpy(out, it->second.data(), n);
    return Read::Found;
  }
  bool write(const char *key, const uint8_t *p, size_t n) override {
    if (writes + 1 == failWriteAt) return false;
    data[key] = Bytes(p, p+n);
    if (++writes == cutAfter) throw Cut{};
    return true;
  }
};

// Build genuine GVC4 bytes independently of the current encoder.
Memory fixture(uint8_t seat, Activity activity=Activity::Idle) {
  Memory m;
  tribe::Save legacy;
  legacy.leader = seat;
  for (int i=1; i<=31; i+=2) legacy.scouts[i] = 40;
  legacy.scouts[33] = 40 | tribe::lost;
  legacy.checksum = legacy.digest();
  auto p = reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"] = Bytes(p, p+sizeof legacy);
  assert(save_migration::run(m, seat) == save_migration::Result::Migrated);
  const auto &archive = m.data.at(save_migration::destinationKey);
  uint32_t origin = save_migration::get32(archive.data()+archive.size()-4);
  Bytes v4(80, 0);
  memcpy(v4.data(), "GVC4", 4);
  save_migration::put16(v4.data()+4, 4);
  v4[6]=seat; v4[7]=uint8_t(activity);
  save_migration::put32(v4.data()+8, origin);
  put64(v4.data()+12, 7);  // personal sessions
  put64(v4.data()+36, 24); // full cohort mentoring sessions
  put64(v4.data()+44, 2);  // duel quarter credits
  put64(v4.data()+52, 7);  // war quarter credits, including a remainder
  if (activity != Activity::Idle) {
    save_migration::put32(v4.data()+20, 60);
    save_migration::put32(v4.data()+24, 40);
    put64(v4.data()+28, 1000);
  }
  if (activity==Activity::Duel || activity==Activity::Warleading ||
      activity==Activity::DuelRecovery || activity==Activity::WarRecovery) {
    bool group = activity==Activity::Warleading || activity==Activity::WarRecovery;
    bool recovering = activity==Activity::DuelRecovery || activity==Activity::WarRecovery;
    Combat c = recovering ? Combat{10, fixedEnemy(group,3), 3, 1}
                          : Combat{30, fixedEnemy(group,1), 1, 6};
    save_migration::put16(v4.data()+60,c.player);
    save_migration::put16(v4.data()+62,c.enemy);
    v4[64]=c.skulls; v4[65]=c.die;
    if (recovering) v4[66]=uint8_t(group ? CombatResult::WarLost : CombatResult::DuelLost);
  }
  v4[68]=uint8_t(Archetype::Melee); v4[69]=uint8_t(Archetype::Ranged);
  v4[70]=uint8_t(Archetype::Stealth); v4[71]=uint8_t(Archetype::Magic);
  v4[72]=1; v4[73]=3; v4[74]=5;
  save_migration::seal(v4.data(),v4.size());
  m.data[key] = v4;
  m.writes=0;
  return m;
}
int ownedBy(const Session &s, unsigned leader) {
  for (int i=0;i<tribe::slots;++i) if (s.owner(i)==int(leader)) return i;
  return -1;
}
void migrationTests() {
  for (uint8_t seat : {1,2}) {
    for (Activity a : {Activity::Idle,Activity::Training,Activity::Mentoring,
                       Activity::Duel,Activity::Warleading,
                       Activity::DuelRecovery,Activity::WarRecovery}) {
      Memory m=fixture(seat,a);
      auto original=m.data;
      Session s(m); assert(s.open(seat,true,0,1010));
      assert(s.leaderActivity(0)==a);
      assert(s.leaderPractice(0)==33);
      assert(s.leaderPractice(1)==25); // appointed leader retains earned follower progress
      assert(s.followerPractice(7)==25);
      assert(s.followerRole(7)==Archetype::Unchosen);
      assert(s.followerPractice(0)==0 && s.followerPractice(33)==0);
      assert(s.owner(1)==-1 && s.owner(3)==-1 && s.owner(5)==-1);
      assert(s.owner(0)==-1 && s.owner(33)==-1 && s.owner(-1)==-1);
      if (a != Activity::Idle) {
        assert(s.leaderRemaining(0)==30);
        assert(s.startSpecialist(0,10,true,0,1010)==Outcome::Rejected);
      }
      if (a==Activity::Mentoring || a==Activity::Warleading || a==Activity::WarRecovery) {
        // The old chief cohort included every present follower, including
        // the three leaders appointed in GVC4.
        for (int i=1;i<=31;i+=2) assert(s.occupiedSlot(i));
      }
      assert(!s.occupiedSlot(0) && !s.occupiedSlot(33));
      for (auto &entry : original) if (entry.first!=key) assert(m.data.at(entry.first)==entry.second);
      Session reboot(m); assert(reboot.open(seat,true,0,1010));
      assert(reboot.leaderActivity(0)==a && reboot.leaderPractice(0)==33);
    }
  }
}
void parallelTests() {
  Memory m=fixture(1);
  Session s(m); assert(s.open(1,true,100,1000));
  int member[4];
  for (unsigned i=0;i<4;++i) {
    member[i]=ownedBy(s,i);
    assert(member[i]>=0 && !s.leaderBusy(i));
  }
  assert(s.startSpecialist(0,60,true,100,1000)==Outcome::Saved);
  assert(s.startMentoring(1,90,true,100,1000)==Outcome::Saved);
  assert(s.startMentoring(2,120,true,100,1000)==Outcome::Saved);
  assert(s.startSpecialist(3,80,true,100,1000)==Outcome::Saved);
  assert(s.anyBusy());
  for (unsigned i=0;i<4;++i) {
    assert(s.leaderBusy(i));
    assert(s.startSpecialist(i,10,true,100,1000)==Outcome::Rejected);
    assert(s.startMentoring(i,10,true,100,1000)==Outcome::Rejected);
  }
  for (int i=0;i<tribe::slots;++i) {
    int owner=s.owner(i);
    assert(s.occupiedSlot(i)==(owner==1 || owner==2 || i==1 || i==3 || i==5));
  }
  assert(s.appoint(1,7,Archetype::Magic,true)==Outcome::Rejected);
  assert(s.checkpoint(159,1059)!=Outcome::StorageError);
  assert(s.leaderRemaining(0)==1 && s.leaderRemaining(1)==31);
  assert(s.checkpoint(160,1060)==Outcome::Completed);
  assert(!s.leaderBusy(0) && s.leaderBusy(1) && s.leaderBusy(2) && s.leaderBusy(3));
  assert(s.leaderPractice(0)==34);
  // Cancel only the selected leader, before its deadline.
  assert(s.cancel(1,189)!=Outcome::StorageError);
  assert(!s.leaderBusy(1) && s.leaderBusy(2) && !s.leaderBusy(3));
  assert(s.roleProgress(member[1],Archetype::Ranged)==0);
  assert(s.cancel(2,220)==Outcome::Completed);
  assert(s.roleProgress(member[2],Archetype::Stealth)==1);
  assert(s.followerPractice(member[2])==26);
  assert(s.leaderPractice(3)==26);
  assert(!s.anyBusy());
  Session reboot(m); assert(reboot.open(1,true,0,1120));
  assert(reboot.roleProgress(member[2],Archetype::Stealth)==1);
  assert(reboot.followerPractice(member[2])==26);
  assert(reboot.leaderPractice(0)==34 && reboot.leaderPractice(3)==26);
  assert(reboot.checkpoint(999,9999)==Outcome::Rejected);
}
void specializationTests() {
  Memory m=fixture(2);
  Session s(m); assert(s.open(2,true,0));
  int member=ownedBy(s,1);
  assert(member>=0 && s.followerRole(member)==Archetype::Unchosen);
  assert(s.confirmFollowerRole(member,Archetype::Ranged,true)==Outcome::Rejected);
  for (uint64_t n=0;n<5;++n) {
    assert(s.startMentoring(1,1,true,n)==Outcome::Saved);
    assert(s.checkpoint(n+1)==Outcome::Completed);
    assert(s.roleProgress(member,Archetype::Ranged)==n+1);
    assert(s.roleProgress(member,Archetype::Magic)==0);
  }
  assert(s.followerRole(member)==Archetype::Unchosen);
  assert(s.confirmFollowerRole(member,Archetype::Ranged,false)==Outcome::Rejected);
  assert(s.confirmFollowerRole(member,Archetype::Magic,true)==Outcome::Rejected);
  assert(s.confirmFollowerRole(member,Archetype::Ranged,true)==Outcome::Saved);
  assert(s.followerRole(member)==Archetype::Ranged);
  assert(s.confirmFollowerRole(member,Archetype::Magic,true)==Outcome::Rejected);
  Session reboot(m); assert(reboot.open(2,true,5));
  assert(reboot.followerRole(member)==Archetype::Ranged);
  assert(reboot.roleProgress(member,Archetype::Ranged)==5);
  assert(reboot.startMentoring(1,1,true,5)==Outcome::Saved);
  assert(reboot.checkpoint(6)==Outcome::Completed);
  assert(reboot.roleProgress(member,Archetype::Ranged)==5);
}
void appointmentTests() {
  Memory m=fixture(1);
  // Leave the third lieutenant position vacant in the legacy record.
  auto &v4=m.data[key]; v4[71]=uint8_t(Archetype::Unchosen); v4[74]=inner_circle::vacant;
  save_migration::seal(v4.data(),v4.size());
  Session s(m); assert(s.open(1,true,0));
  int trained=ownedBy(s,1), untrained=ownedBy(s,0);
  assert(trained>=0 && untrained>=0 && trained!=untrained);
  assert(s.startMentoring(1,5,true,0)==Outcome::Saved);
  assert(s.appoint(3,untrained,Archetype::Magic,true)==Outcome::Rejected);
  assert(s.checkpoint(5)==Outcome::Completed);
  for (uint64_t t=5;t<9;++t) {
    assert(s.startMentoring(1,1,true,t)==Outcome::Saved);
    assert(s.checkpoint(t+1)==Outcome::Completed);
  }
  assert(s.confirmFollowerRole(trained,Archetype::Ranged,true)==Outcome::Saved);
  assert(s.appoint(3,trained,Archetype::Magic,true)==Outcome::Rejected);
  assert(s.appoint(3,untrained,Archetype::Magic,false)==Outcome::Rejected);
  assert(s.appoint(3,untrained,Archetype::Magic,true)==Outcome::Saved);
  assert(s.owner(untrained)==-1 && s.followerRole(untrained)==Archetype::Magic);
  assert(s.leaderPractice(3)==25);
  Session reboot(m); assert(reboot.open(1,true,9));
  assert(reboot.leaderPractice(3)==25 && reboot.followerRole(trained)==Archetype::Ranged);
}
void invalidRecordTests() {
  Memory original=fixture(1);
  Session migrate(original); assert(migrate.open(1,true,0));
  Bytes good=original.data.at(key);
  // Each edited field is resealed so these test semantic validation too.
  const size_t offsets[]={4,6,8,circleMembersAt, // absent slot must not gain credit
    circleMembersAt+7*circleMemberSize+8, // quarter outside 0..3
    circleMembersAt+7*circleMemberSize+9, // invalid role
    circleMembersAt+7*circleMemberSize+10, // too many sessions
    circleWorkAt+16,circleWorkAt+17,circleFlagsAt};
  for (size_t offset:offsets) {
    Memory m=original; auto &bad=m.data[key]; bad[offset]=254;
    save_migration::seal(bad.data(),bad.size()); Bytes before=bad;
    Session s(m); assert(!s.open(1,true,0) && m.data.at(key)==before);
  }
  {
    Memory m=original; m.data[key].back()^=1;
    Session s(m); assert(!s.open(1,true,0));
  }
  {
    Memory m=original; m.data[key].push_back(0);
    Session s(m); assert(!s.open(1,true,0));
  }
  {
    Memory m=original; m.data.erase(key);
    Session s(m); assert(!s.open(1,true,0));
  }
  {
    Memory m=original; Session s(m); assert(!s.open(2,true,0));
  }
  {
    Memory m=original; Session s(m); assert(s.open(1,true,0));
    m.failWriteAt=m.writes+1;
    assert(s.startSpecialist(0,10,true,0)==Outcome::StorageError && !s.ready());
    assert(m.data.at(key)==good);
    m.failWriteAt=-1; assert(s.open(1,true,0) && !s.anyBusy());
  }
}
void recoveryTests() {
  // Every possible interruption in the upgrade leaves a recoverable record.
  for (int cut=1;cut<=2;++cut) {
    Memory m=fixture(1,Activity::Mentoring); m.cutAfter=cut;
    Session s(m);
    bool interrupted=false;
    try { s.open(1,true,0,1010); } catch (const Cut &) { interrupted=true; }
    assert(interrupted);
    m.cutAfter=-1;
    Session recovered(m); assert(recovered.open(1,true,0,1010));
    assert(recovered.leaderRemaining(0)==30);
    assert(recovered.checkpoint(30,1040)==Outcome::Completed);
    assert(recovered.followerPractice(7)==26);
    Session again(m); assert(again.open(1,true,0,9999));
    assert(again.followerPractice(7)==26 && !again.anyBusy());
  }
  for (bool cut : {false,true}) {
    Memory m=fixture(2);
    Session s(m); assert(s.open(2,true,0,1000));
    int member=ownedBy(s,1);
    assert(s.startMentoring(1,60,true,0,1000)==Outcome::Saved);
    m.writes=0;
    if (cut) m.cutAfter=1; else m.failReadAfter=1;
    try {
      auto outcome=s.checkpoint(60,1060);
      assert(!cut && outcome==Outcome::StorageError && !s.ready());
    } catch (const Cut &) { assert(cut); }
    m.cutAfter=m.failReadAfter=-1;
    Session reboot(m); assert(reboot.open(2,true,0,1060));
    assert(reboot.followerPractice(member)==26);
    assert(reboot.roleProgress(member,Archetype::Ranged)==1);
    Session again(m); assert(again.open(2,true,0,9999));
    assert(again.followerPractice(member)==26);
    assert(again.roleProgress(member,Archetype::Ranged)==1);
  }
  // OTA checkpoint, restart without a clock, then delayed synchronization.
  Memory m=fixture(1);
  Session s(m); assert(s.open(1,true,0,1000));
  int member=ownedBy(s,1);
  assert(s.startMentoring(1,100,true,0,1000)==Outcome::Saved);
  assert(s.checkpoint(20,1020)==Outcome::Saved);
  Session reboot(m); assert(reboot.open(1,true,0));
  assert(reboot.checkpoint(10)==Outcome::Saved);
  assert(reboot.synchronize(20,1050)!=Outcome::StorageError);
  assert(reboot.leaderRemaining(1)==50);
  assert(reboot.checkpoint(70,1100)==Outcome::Completed);
  assert(reboot.followerPractice(member)==26);
  assert(reboot.roleProgress(member,Archetype::Ranged)==1);
}
int main() {
  migrationTests();
  parallelTests();
  specializationTests();
  appointmentTests();
  invalidRecordTests();
  recoveryTests();
}
