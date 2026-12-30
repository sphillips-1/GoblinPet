#include "chieftain_training.h"
#include <cassert>
#include <map>
#include <string>
#include <vector>
using namespace chieftain;
using Bytes=std::vector<uint8_t>;
using A=inner_circle::Archetype;
using C=rival_coop::Phase;
struct Memory : Store {
  std::map<std::string,Bytes> data;
  bool fail=false, breakReadback=false, failNextRead=false;
  Read read(const char *k,uint8_t *p,size_t cap,size_t &n) override {
    if (failNextRead) { failNextRead=false; return Read::Error; }
    auto it=data.find(k);
    if (it==data.end()) return Read::Missing;
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(p,it->second.data(),n); return Read::Found;
  }
  bool write(const char *k,const uint8_t *p,size_t n) override {
    if (fail) return false;
    data[k]={p,p+n};
    if (breakReadback) { breakReadback=false; failNextRead=true; }
    return true;
  }
};
void prepare(Memory &m) {
  tribe::Save legacy; legacy.leader=1; legacy.checksum=legacy.digest();
  auto p=reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"]={p,p+sizeof legacy};
  assert(save_migration::run(m,1)==save_migration::Result::Migrated);
  Session s(m); assert(s.open(1,true,0,1000,true));
  assert(s.chooseChief(A::Melee,true)==Outcome::Saved);
  auto &r=m.data.at(key); put64(r.data()+12,100); save_migration::seal(r.data(),r.size());
  Session leaders(m); assert(leaders.open(1,true,0,1000));
  for (unsigned l=1;l<4;++l) assert(leaders.appointRecruit(l,A(l+1),true)==Outcome::Saved);
}
void unlock(Memory &m) {
  auto &r=m.data.at(key);
  r[livingEventsAt+48]=living_legendary::allLegends;
  save_migration::seal(r.data(),r.size());
}
int main() {
  Memory m; prepare(m);
  Session s(m); assert(s.open(1,true,0,1000));
  assert(s.assignPatrol(0,0,1000)==Outcome::Saved);
  assert(s.startWork(1,100,true,0,1000,false)==Outcome::Saved);
  assert(s.startWork(2,200,true,0,1000,true)==Outcome::Saved);
  assert(s.rivalRallyReady());
  assert(s.beginRivalRally(42,10,1010)==Outcome::Saved);
  assert(s.rivalRallyId()==42 && s.leaderRemainingAt(1,500)==90);
  assert(s.world().patrolSeconds[0]==10);
  assert(s.cancel(1,500,1500)==Outcome::Rejected);
  assert(s.startWork(3,20,true,500,1500,false)==Outcome::Rejected);
  assert(s.checkpoint(500,1500,false,true)==Outcome::Rejected);
  assert(s.endRivalRally(43,500,1500)==Outcome::Rejected);
  Session reboot(m); assert(reboot.open(1,true,0,5000));
  assert(reboot.rivalRallyId()==42 && reboot.leaderRemainingAt(1,400)==90);
  assert(reboot.world().patrolSeconds[0]==10);
  assert(reboot.endRivalRally(42,50,5050)==Outcome::Saved);
  assert(reboot.endRivalRally(42,60,5060)==Outcome::Unchanged);
  assert(reboot.beginRivalRally(42,60,5060)==Outcome::Rejected);
  assert(reboot.checkpoint(60,5060,false,true)==Outcome::Saved);
  assert(reboot.leaderRemaining(1)==80 && reboot.world().patrolSeconds[0]==20);

  // Upgrade the previous GVCX record without changing activity or world data.
  Memory old; prepare(old);
  auto &v10=old.data.at(key); v10.resize(circleV10RecordSize);
  memcpy(v10.data(),"GVCX",4); save_migration::put16(v10.data()+4,10);
  save_migration::seal(v10.data(),v10.size());
  Session migrated(old); assert(migrated.open(1,true,0,1000));
  assert(old.data.at(key).size()==circleRecordSize);

  Memory coop; prepare(coop); unlock(coop);
  Session c(coop); assert(c.open(1,true,0,1000));
  auto enemy=living_legendary::catalog(0).enemy;
  assert(c.prepareCoopOffer(90,123,enemy,80,2,0,1000)==Outcome::Saved);
  assert(c.rivalCoop().localSerial==1 && c.rivalRallyId()==90);
  assert(c.endRivalRally(90,0,1000)==Outcome::Rejected);
  assert(c.bindCoop(90,124,1,2,enemy,80,3,10,true)==Outcome::Rejected);
  assert(c.bindCoop(90,123,1,2,enemy,80,3,10,false)==Outcome::Saved);
  assert(c.bindCoop(90,123,1,2,enemy,80,3,20,true)==Outcome::Saved);
  assert(c.rivalCoop().phase==C::Fighting);
  assert(c.checkpoint(30,1030,false,true)==Outcome::Saved);
  assert(c.rivalCoop().remaining==110); // time before Commit was not credited
  assert(c.markCoopAcknowledged(90,123,1,2)==Outcome::Saved);
  Session cboot(coop); assert(cboot.open(1,true,0,9000));
  assert(cboot.rivalCoop().remaining==110 && cboot.rivalCoop().acknowledged);
  assert(cboot.checkpoint(110,9110,false,true)==Outcome::Completed);
  assert(cboot.rivalCoop().phase==C::Complete);
  assert(cboot.legendRecords().wins[0]==1);
  auto credit=cboot.leaderPractice(0);
  assert(cboot.checkpoint(200,9200,false,true)==Outcome::Rejected);
  assert(cboot.endRivalRally(90,200,9200)==Outcome::Saved);
  Session cagain(coop); assert(cagain.open(1,true,0,10000));
  assert(cagain.legendRecords().wins[0]==1 && cagain.leaderPractice(0)==credit);
  assert(cagain.rivalCoop().counter==1 && !cagain.rivalRallyId());

  Memory loss; prepare(loss);
  Session accept(loss); assert(accept.open(1,true,0,1000));
  assert(accept.prepareCoopAccept(91,123,7,living_legendary::catalog(2).enemy,40,1,true,40,1,0,1000)==Outcome::Saved);
  assert(accept.bindCoop(91,123,1,7,living_legendary::catalog(2).enemy,40,1,0,true)==Outcome::Saved);
  assert(accept.checkpoint(120,1120,false,true)==Outcome::Completed);
  assert(accept.rivalCoop().phase==C::Recovering && accept.rivalCoop().remaining==180);
  assert(accept.endRivalRally(91,120,1120)==Outcome::Rejected);
  assert(accept.checkpoint(300,1300,false,true)==Outcome::Saved);
  assert(accept.rivalCoop().phase==C::Complete);
  assert(accept.endRivalRally(91,300,1300)==Outcome::Rejected);
  assert(accept.markCoopAcknowledged(91,123,1,7)==Outcome::Saved);
  assert(accept.endRivalRally(91,300,1300)==Outcome::Saved);
  assert(!accept.legendRecords().wins[2]);

  // Either side of a failed write/readback can reboot safely. A committed
  // settlement must never pay again even when its readback failed.
  for (unsigned fault=0;fault<2;++fault) {
    Memory interrupted; prepare(interrupted);
    Session before(interrupted); assert(before.open(1,true,0,1000));
    auto legend=living_legendary::catalog(0).enemy;
    assert(before.prepareCoopAccept(92,123,8,legend,100,3,true,100,3,0,1000)==Outcome::Saved);
    assert(before.bindCoop(92,123,1,8,legend,100,3,0,true)==Outcome::Saved);
    if (fault) interrupted.breakReadback=true;
    else interrupted.fail=true;
    assert(before.checkpoint(120,1120,false,true)==Outcome::StorageError);
    assert(!before.ready());
    interrupted.fail=false;
    Session recovered(interrupted); assert(recovered.open(1,true,0,9000));
    if (recovered.rivalCoop().phase==C::Fighting)
      assert(recovered.checkpoint(120,9120,false,true)==Outcome::Completed);
    assert(recovered.rivalCoop().phase==C::Complete);
    assert(recovered.legendRecords().wins[0]==1);
    auto earned=recovered.leaderPractice(0);
    assert(recovered.checkpoint(200,9200,false,true)==Outcome::Rejected);
    assert(recovered.leaderPractice(0)==earned && recovered.legendRecords().wins[0]==1);
  }
}
