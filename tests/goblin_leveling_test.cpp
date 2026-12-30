#include "chieftain_training.h"
#include "tribe_training.h"
#include <cassert>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
struct Memory : save_migration::Store {
  std::map<std::string,std::vector<uint8_t>> data;
  bool fail=false;
  save_migration::Read read(const char *key,uint8_t *out,size_t cap,size_t &n) override {
    auto it=data.find(key);
    if (it==data.end()) return save_migration::Read::Missing;
    n=it->second.size();
    if (n>cap) return save_migration::Read::Error;
    memcpy(out,it->second.data(),n);
    return save_migration::Read::Found;
  }
  bool write(const char *key,const uint8_t *p,size_t n) override {
    if (fail) return false;
    data[key]={p,p+n};
    return true;
  }
};
int main() {
  using namespace tribe;
  Save legacy;
  legacy.leader=1; legacy.format=2;
  for (int i=0;i<25;++i) legacy.scouts[i]=40;
  legacy.scouts[30]=40|lost;
  legacy.checksum=legacy.digest();
  Save leveled=legacy;
  assert(migrateRoles(leveled) && leveled.party()==16);
  assert(leveled.scouts[0]==baseGoblin && !leveled.scouts[15]);
  assert(leveled.scouts[30]==(baseGoblin|lost));
  assert(leveled.depart(0) && leveled.scouts[leveled.target]==(baseGoblin|lost));
  assert(leveled.advance() && leveled.advance() && leveled.advance());
  assert(leveled.party()==17); // The migration does not impose a cap.
  assert(train(leveled,0,Warrior) && leveled.scouts[0]==42);
  Training training;
  training.checksum=training.digest();
  assert(training.valid());
  assert(training.start(leveled,1,Rogue,1000));
  assert(!training.start(leveled,1,Warrior,1000));
  for (int i=1;i<=60;++i) training.advance(1,1000+i);
  assert(!training.left[1] && train(leveled,1,Rogue) && leveled.scouts[1]==43);
  training.clear(1);
  training.checksum=training.digest();
  assert(training.valid());
  training.role[1]=5;
  training.checksum=training.digest();
  assert(!training.valid());

  leveled.phase=Home;
  leveled.checksum=leveled.digest();
  Memory modern;
  const auto *p=reinterpret_cast<const uint8_t *>(&leveled);
  modern.data["a"]={p,p+sizeof leveled};
  assert(save_migration::run(modern,1)==save_migration::Result::Migrated);
  const auto &envelope=modern.data[save_migration::destinationKey];
  assert(!memcmp(envelope.data(),"GVS4",4));
  Session imported(modern);
  assert(imported.open(1,true,0,0,true));
  assert(imported.followerRole(0)==inner_circle::Archetype::Melee);
  assert(imported.applyLeveling(0)==Outcome::Rejected);

  Memory m;
  p=reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"]={p,p+sizeof legacy};
  assert(save_migration::run(m,1)==save_migration::Result::Migrated);
  auto archive=m.data[save_migration::destinationKey];
  Session s(m);
  assert(s.open(1,true,0,0,true) && s.followerCount()==25);
  assert(s.applyLeveling(0)==Outcome::Completed && s.followerCount()==15);
  assert(s.applyLeveling(0)==Outcome::Rejected);
  assert(m.data[save_migration::destinationKey]==archive);
  assert(s.chooseChief(inner_circle::Archetype::Stealth,true)==Outcome::Saved);
  for (unsigned i=0;i<roleSessions;++i) {
    assert(s.startMentoring(0,1,true,i)==Outcome::Saved);
    assert(s.checkpoint(i+1)==Outcome::Completed);
  }
  assert(s.roleProgress(0,inner_circle::Archetype::Stealth)==roleSessions);
  assert(s.confirmFollowerRole(0,inner_circle::Archetype::Stealth,true)==Outcome::Saved);
  assert(s.followerRole(0)==inner_circle::Archetype::Stealth);
  Session reboot(m);
  assert(reboot.open(1,true,10) && reboot.followerCount()==15);
  assert(reboot.followerRole(0)==inner_circle::Archetype::Stealth);
  assert(reboot.applyLeveling(10)==Outcome::Rejected);
}
