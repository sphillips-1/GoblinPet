#include "chieftain_training.h"
#include "king_menu_view.h"
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
struct Memory : Store {
  std::map<std::string,std::vector<uint8_t>> bytes;
  bool fail=false;
  Read read(const char *k,uint8_t *p,size_t cap,size_t &n) override {
    auto it=bytes.find(k);
    if (it==bytes.end()) return Read::Missing;
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(p,it->second.data(),n); return Read::Found;
  }
  bool write(const char *k,const uint8_t *p,size_t n) override {
    if (fail) return false;
    bytes[k]={p,p+n}; return true;
  }
};
int main() {
  Memory m;
  tribe::Save original; original.leader=3; original.checksum=original.digest();
  const auto *raw=reinterpret_cast<const uint8_t *>(&original);
  m.bytes["a"]={raw,raw+sizeof original};
  assert(save_migration::run(m,3)==save_migration::Result::Migrated);
  const auto archive=m.bytes[save_migration::destinationKey];
  Session s(m);
  assert(s.open(3,true,0,0,true));
  assert(s.followerCount()==0 && s.canRescue());
  // Upgrade an actual v12-shaped record without changing the archived roster.
  auto &current=m.bytes[key];
  std::vector<uint8_t> old(current.begin(),current.begin()+circleV12RecordSize);
  memcpy(old.data(),"GVCZ",4); save_migration::put16(old.data()+4,12);
  save_migration::seal(old.data(),old.size()); current=old;
  assert(s.open(3,true,0) && m.bytes[key].size()==circleRecordSize);
  assert(warband::recruitment(UINT64_MAX)==0);
  assert(!s.canAppointRecruit(1));
  assert(s.appointRecruit(1,inner_circle::Archetype::Melee,true)==Outcome::Rejected);
  // Practice alone cannot create a follower.
  assert(s.start(1,true,1)==Outcome::Saved);
  assert(s.checkpoint(2)==Outcome::Completed);
  assert(s.current().leaderPractice()==1 && s.followerCount()==0);
  assert(s.startRescue(3)==Outcome::Saved && s.anyBusy());
  assert(s.start(1,true,4)==Outcome::Rejected);
  assert(s.freeRescue(4)==Outcome::Rejected);
  assert(s.checkpoint(48)==Outcome::Saved);
  // Restart retains the journey checkpoint and awards nothing while off.
  Session resumed(m);
  assert(resumed.open(3,true,0,5000));
  assert(resumed.rescueAt(0).remaining==45 && resumed.followerCount()==0);
  assert(resumed.checkpoint(45)==Outcome::Saved);
  assert(resumed.rescueAt(45).phase==rescue_recruitment::Phase::Captive);
  assert(resumed.checkpoint(100)==Outcome::Unchanged && resumed.followerCount()==0);
  assert(resumed.freeRescue(100)==Outcome::Saved);
  assert(resumed.checkpoint(115)==Outcome::Completed);
  assert(resumed.followerCount()==1 && resumed.presentFollower(0));
  assert(m.bytes[save_migration::destinationKey]==archive);
  Session again(m);
  assert(again.open(3,true,0) && again.followerCount()==1 && again.presentFollower(0));
  assert(again.checkpoint(100)==Outcome::Rejected || again.followerCount()==1);
  assert(again.startRescue(101)==Outcome::Saved);
  assert(again.rescueAt(101).remaining==100);
  assert(again.checkpoint(201)==Outcome::Saved);
  assert(again.freeRescue(201)==Outcome::Saved);
  m.fail=true;
  assert(again.checkpoint(216)==Outcome::StorageError);
  m.fail=false;
  Session recovered(m);
  assert(recovered.open(3,true,0) && recovered.followerCount()==1);
  assert(recovered.checkpoint(15)==Outcome::Completed && recovered.followerCount()==2);
  assert(recovered.presentFollower(1));
  assert(recovered.chooseChief(inner_circle::Archetype::Melee,true)==Outcome::Saved);
  assert(recovered.appoint(1,0,inner_circle::Archetype::Ranged,true)==Outcome::Rejected);
  for (uint64_t t=16;t<41;++t) {
    assert(recovered.start(1,true,t,0,Activity::Mentoring)==Outcome::Saved);
    assert(recovered.checkpoint(t+1)==Outcome::Completed);
  }
  assert(recovered.eligible(0));
  assert(recovered.appoint(1,0,inner_circle::Archetype::Ranged,true)==Outcome::Saved);
  assert(recovered.followerCount()==2 && !recovered.canAppointRecruit(2));
  for (int i=0;i<4;++i) {
    auto r=kingMenuView::campAction(i);
    assert(r.contains(r.x,r.y) && r.contains(r.x+r.w-1,r.y+r.h-1));
  }
}
