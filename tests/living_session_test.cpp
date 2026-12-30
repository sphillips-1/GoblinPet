#include "chieftain_training.h"
#include <cassert>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
struct Memory : Store {
  std::map<std::string,std::vector<uint8_t>> data;
  bool fail=false;
  Read read(const char *key,uint8_t *out,size_t cap,size_t &n) override {
    auto it=data.find(key);
    if (it==data.end()) return Read::Missing;
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(out,it->second.data(),n);
    return Read::Found;
  }
  bool write(const char *key,const uint8_t *p,size_t n) override {
    if (fail) return false;
    data[key]={p,p+n}; return true;
  }
};
void pending(Memory &m,living_encounters::Id id) {
  auto &record=m.data.at(key);
  auto *e=record.data()+livingEventsAt;
  save_migration::put32(e,123);
  save_migration::put32(e+4,0);
  save_migration::put32(e+8,1);
  save_migration::put16(e+12,uint16_t(id));
  e[14]=uint8_t(living_encounters::Phase::Pending); e[15]=0;
  save_migration::seal(record.data(),record.size());
}
int main() {
  Memory m;
  tribe::Save legacy; legacy.leader=1; legacy.checksum=legacy.digest();
  const auto *p=reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"]={p,p+sizeof legacy};
  assert(save_migration::run(m,1)==save_migration::Result::Migrated);
  Session s(m); assert(s.open(1,true,0,1000,true));
  assert(s.assignPatrol(0,0)==Outcome::Rejected);
  assert(s.chooseChief(inner_circle::Archetype::Melee,true)==Outcome::Saved);
  assert(s.assignPatrol(0,0,1000)==Outcome::Saved);
  assert(s.startWork(0,30,true,0,1000,false)==Outcome::Rejected);
  assert(s.checkpoint(59,1059)==Outcome::Saved);
  assert(s.world().remainder==59 && s.world().patrolSeconds[0]==59);
  Session reboot(m); assert(reboot.open(1,true,0,100000));
  assert(reboot.world().remainder==59 && reboot.world().patrolSeconds[0]==59);
  assert(reboot.checkpoint(1,100001)==Outcome::Saved);
  assert(reboot.world().readiness==1 && reboot.world().remainder==0);
  assert(reboot.recallPatrol(2,100002)==Outcome::Saved);
  assert(!reboot.patrolActive() && reboot.world().remainder==1);
  assert(reboot.startWork(0,30,true,2,100002,false)==Outcome::Saved);
  assert(reboot.assignPatrol(0,2)==Outcome::Rejected);
  assert(reboot.checkpoint(32,100032)==Outcome::Completed);
  assert(reboot.assignPatrol(0,32,100032)==Outcome::Saved);
  m.fail=true;
  assert(reboot.recallPatrol(40,100040)==Outcome::StorageError);
  assert(!reboot.ready());

  // GVC9 migration retains patrol history and initializes a running-only timer.
  Memory old;
  old.data=m.data;
  auto &v9=old.data.at(key);
  v9.resize(circleV9RecordSize);
  memcpy(v9.data(),"GVC9",4); save_migration::put16(v9.data()+4,9);
  save_migration::seal(v9.data(),v9.size());
  Session migrated(old); assert(migrated.open(1,true,0,100040));
  assert(migrated.world().patrolSeconds[0]==61 && migrated.encounter().delay>=living_encounters::minDelay);
  assert(v9.size()==circleRecordSize);

  Memory tribe;
  tribe::Save empty; empty.leader=1; empty.checksum=empty.digest();
  p=reinterpret_cast<const uint8_t *>(&empty);
  tribe.data["a"]={p,p+sizeof empty};
  assert(save_migration::run(tribe,1)==save_migration::Result::Migrated);
  Session founder(tribe); assert(founder.open(1,true,0,1000,true));
  assert(founder.chooseChief(inner_circle::Archetype::Melee,true)==Outcome::Saved);
  auto &rec=tribe.data.at(key);
  put64(rec.data()+12,100); save_migration::seal(rec.data(),rec.size());
  Session leaders(tribe); assert(leaders.open(1,true,0,1000));
  for (unsigned l=1;l<4;++l)
    assert(leaders.appointRecruit(l,inner_circle::Archetype(l+1),true)==Outcome::Saved);
  assert(leaders.assignPatrol(0,0,1000)==Outcome::Saved);
  assert(leaders.startWork(1,20,true,0,1000,false)==Outcome::Saved);
  assert(leaders.startWork(2,40,true,0,1000,false)==Outcome::Saved);
  pending(tribe,living_encounters::Id::Raiders);
  Session hostile(tribe); assert(hostile.open(1,true,0,1000));
  assert(hostile.worldLocked() && hostile.startWork(3,10,true,0,1000,false)==Outcome::Rejected);
  assert(hostile.acknowledgeEncounter(0,1000,true)==Outcome::Rejected);
  assert(hostile.acknowledgeEncounter(0,1000)==Outcome::Saved);
  assert(hostile.defenseState().phase==living_defense::Phase::Intercept);
  assert(hostile.checkpoint(20,1020)==Outcome::Completed);
  assert(hostile.defenseState().phase==living_defense::Phase::Camp);
  assert(hostile.defenseState().participants & (1u<<1)); // completed at the boundary
  assert(!(hostile.defenseState().participants & (1u<<2)));
  assert(hostile.checkpoint(50,1050)==Outcome::Completed);
  assert(!hostile.worldLocked() && hostile.worldRecovery(0)==120);
  assert(hostile.world().patrolSeconds[0]==0);
  Session after(tribe); assert(after.open(1,true,0,2000));
  const auto credit=after.current().warCredit;
  after.checkpoint(1,2001);
  assert(after.current().warCredit==credit); // no reward replay

  pending(tribe,living_encounters::Id::Feast);
  Session friendly(tribe); assert(friendly.open(1,true,0,2001));
  assert(friendly.acknowledgeEncounter(0,2001)==Outcome::Saved);
  const auto readiness=friendly.world().readiness;
  assert(friendly.checkpoint(8,2009)==Outcome::Completed);
  assert(!friendly.worldLocked() && friendly.world().readiness==readiness);
  const auto earned=friendly.current().warCredit;
  Session repeat(tribe); assert(repeat.open(1,true,0,3000));
  repeat.checkpoint(20,3020);
  assert(repeat.current().warCredit==earned);
}
