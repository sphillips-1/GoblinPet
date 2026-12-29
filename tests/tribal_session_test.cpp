#include "chieftain_training.h"
#include <assert.h>
#include <map>
#include <string>
#include <vector>
using namespace chieftain;
using inner_circle::Archetype;
using Bytes=std::vector<uint8_t>;

struct Memory : Store {
  std::map<std::string,Bytes> data;
  bool fail=false;
  Read read(const char *k,uint8_t *p,size_t cap,size_t &n) override {
    auto it=data.find(k);
    if (it==data.end()) return Read::Missing;
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(p,it->second.data(),n); return Read::Found;
  }
  bool write(const char *k,const uint8_t *p,size_t n) override {
    if (fail) return false;
    data[k]=Bytes(p,p+n); return true;
  }
};

void prepare(Memory &m) {
  tribe::Save legacy; legacy.leader=1;
  for (int i=0;i<4;++i) legacy.scouts[i]=40;
  legacy.checksum=legacy.digest();
  auto p=reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"]=Bytes(p,p+sizeof legacy);
  assert(save_migration::run(m,1)==save_migration::Result::Migrated);
  Session initial(m); assert(initial.open(1,true,0,1000,true));
  assert(initial.chooseChief(Archetype::Melee,true)==Outcome::Saved);
  auto &record=m.data.at(key);
  for (int i=0;i<4;++i) put64(record.data()+circleMembersAt+i*circleMemberSize,25);
  save_migration::seal(record.data(),record.size());
  Session leaders(m); assert(leaders.open(1,true,0,1000));
  assert(leaders.appoint(1,0,Archetype::Ranged,true)==Outcome::Saved);
  assert(leaders.appoint(2,1,Archetype::Stealth,true)==Outcome::Saved);
  assert(leaders.appoint(3,2,Archetype::Magic,true)==Outcome::Saved);
}

int main() {
  Memory m; prepare(m);
  Session s(m); assert(s.open(1,true,0,1000));
  const uint16_t strong[4]={30,30,30,30}, weak[4]={1,1,1,1};
  assert(s.startTribal(strong,2,1,true,0,1000)==Outcome::Saved);
  assert(s.tribalBusy() && s.anyBusy() && s.leaderBusy(3));
  assert(s.startWork(0,60,true,0,1000,false)==Outcome::Rejected);
  assert(s.startCombat(0,false,1,1,true,0,1000)==Outcome::Rejected);
  assert(s.checkpoint(20,1020)==Outcome::Saved);
  assert(s.tribalRemainingAt(30)==210);
  Session resumed(m); assert(resumed.open(1,true,0,1240));
  assert(!resumed.tribalBusy() && resumed.tribalState().result==tribal_combat::Result::Won);
  assert(resumed.leaderPractice(0)==2 && resumed.leaderPractice(1)==27);
  Session again(m); assert(again.open(1,true,0,1300));
  assert(again.leaderPractice(0)==2 && again.leaderPractice(1)==27);
  assert(again.startTribal(weak,3,1,true,0,1300)==Outcome::Saved);
  assert(again.checkpoint(360,1660)==Outcome::Completed);
  assert(again.tribalBusy() && again.tribalState().phase==tribal_combat::Phase::Recovering);
  assert(again.followerQuarter(0)==1);
  Session recovered(m); assert(recovered.open(1,true,0,1900));
  assert(!recovered.tribalBusy() && recovered.followerQuarter(0)==1);
  m.fail=true;
  assert(recovered.startTribal(strong,1,1,true,0,1900)==Outcome::StorageError);
  assert(!recovered.ready());

  // Clock trust arriving after a reboot must include offline time only once.
  Memory clock; prepare(clock);
  Session before(clock); assert(before.open(1,true,0,1000));
  assert(before.startTribal(strong,2,1,true,0,1000)==Outcome::Saved);
  assert(before.checkpoint(20,1020)==Outcome::Saved);
  Session untrusted(clock); assert(untrusted.open(1,true,0));
  assert(untrusted.checkpoint(30)==Outcome::Saved);
  assert(untrusted.synchronize(40,1100)==Outcome::Saved);
  assert(untrusted.tribalRemainingAt(40)==140);
  Session clockReboot(clock); assert(clockReboot.open(1,true,0,1100));
  assert(clockReboot.tribalRemainingAt(0)==140);

  // A GVC6 record keeps its existing leader timer through the upgrade.
  Memory old; prepare(old);
  Session previous(old); assert(previous.open(1,true,0,1000));
  assert(previous.startCombat(0,false,2,3,true,0,1000)==Outcome::Saved);
  auto &record=old.data.at(key);
  record.resize(circleV6RecordSize);
  memcpy(record.data(),"GVC6",4); save_migration::put16(record.data()+4,6);
  save_migration::seal(record.data(),record.size());
  Session upgraded(old); assert(upgraded.open(1,true,0,1010));
  assert(old.data.at(key).size()==circleRecordSize);
  assert(upgraded.leaderActivity(0)==Activity::Duel && upgraded.leaderRemaining(0)==110);

  // Automatic recruits make group activities available without legacy slots.
  Memory solo;
  tribe::Save legacy; legacy.leader=1; legacy.checksum=legacy.digest();
  auto p=reinterpret_cast<const uint8_t *>(&legacy);
  solo.data["a"]=Bytes(p,p+sizeof legacy);
  assert(save_migration::run(solo,1)==save_migration::Result::Migrated);
  Session chief(solo); assert(chief.open(1,true,0,1000,true));
  for (unsigned i=0;i<5;++i) {
    assert(chief.startWork(0,1,true,i,1000+i,false)==Outcome::Saved);
    assert(chief.checkpoint(i+1,1001+i)==Outcome::Completed);
  }
  assert(chief.startWork(0,10,true,5,1005,true)==Outcome::Saved);
  Session chiefReboot(solo); assert(chiefReboot.open(1,true,0,1006));
  assert(chiefReboot.leaderActivity(0)==Activity::Mentoring);
  assert(chiefReboot.checkpoint(9,1015)==Outcome::Completed);
  assert(chiefReboot.startCombat(0,true,1,6,true,9,1015)==Outcome::Saved);
  const auto expected=rollCombat(true,1,6,6,0,1);
  assert(chiefReboot.leaderCombat(0).player==expected.player);
  Session fightReboot(solo); assert(fightReboot.open(1,true,0,1016));
  assert(fightReboot.leaderActivity(0)==Activity::Warleading);

  // A fresh tribe can appoint collective recruits without legacy scouts.
  Memory fresh;
  tribe::Save empty; empty.leader=1; empty.checksum=empty.digest();
  auto q=reinterpret_cast<const uint8_t *>(&empty);
  fresh.data["a"]=Bytes(q,q+sizeof empty);
  assert(save_migration::run(fresh,1)==save_migration::Result::Migrated);
  Session init(fresh); assert(init.open(1,true,0,1000,true));
  assert(init.chooseChief(Archetype::Melee,true)==Outcome::Saved);
  auto &f=fresh.data.at(key);
  put64(f.data()+12,75); save_migration::seal(f.data(),f.size());
  // Existing GVC7 saves upgrade without changing the chief's credit.
  f.resize(circleV7RecordSize);
  memcpy(f.data(),"GVC7",4); save_migration::put16(f.data()+4,7);
  save_migration::seal(f.data(),f.size());
  Session recruits(fresh); assert(recruits.open(1,true,0,1000));
  assert(f.size()==circleRecordSize && recruits.leaderPractice(0)==75);
  assert(!recruits.canAppointRecruit(0));
  assert(recruits.appointRecruit(1,Archetype::Ranged,false)==Outcome::Rejected);
  assert(recruits.appointRecruit(1,Archetype::Ranged,true)==Outcome::Saved);
  assert(recruits.appointRecruit(2,Archetype::Stealth,true)==Outcome::Saved);
  assert(recruits.appointRecruit(3,Archetype::Magic,true)==Outcome::Saved);
  assert(recruits.current().circle.followers[0]==inner_circle::recruitId(1));
  assert(recruits.leaderPractice(1)==25);
  assert(recruits.startWork(1,1,true,0,1000,false)==Outcome::Saved);
  Session resumedRecruit(fresh); assert(resumedRecruit.open(1,true,0,1001));
  assert(resumedRecruit.leaderPractice(1)==26);
  assert(resumedRecruit.startTribal(strong,1,6,true,0,1001)==Outcome::Saved);
  assert(resumedRecruit.checkpoint(120,1121)==Outcome::Completed);
  assert(resumedRecruit.leaderPractice(1)==27);
  Session persisted(fresh); assert(persisted.open(1,true,0,1121));
  assert(persisted.leaderPractice(1)==27);
}
