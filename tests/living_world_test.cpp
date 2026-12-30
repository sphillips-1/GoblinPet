#include "chieftain_training.h"
#include <cassert>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
using Bytes=std::vector<uint8_t>;
struct Memory : Store {
  std::map<std::string,Bytes> data;
  bool fail=false;
  Read read(const char *key,uint8_t *out,size_t cap,size_t &n) override {
    auto it=data.find(key);
    if (it==data.end()) return Read::Missing;
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(out,it->second.data(),n); return Read::Found;
  }
  bool write(const char *key,const uint8_t *p,size_t n) override {
    if (fail) return false;
    data[key]=Bytes(p,p+n); return true;
  }
};

int main() {
  using namespace living_world;
  living_world::State world;
  assert(patrolBonus(world,0)==0 && patrolBonus(world,4)==0);
  world.patrolSeconds[1]=secondsPerPatrolTier-1; assert(!patrolBonus(world,1));
  ++world.patrolSeconds[1]; assert(patrolBonus(world,1)==1);
  world.patrolSeconds[1]=UINT64_MAX; assert(patrolBonus(world,1)==3);
  world=living_world::State{};
  assert(valid(world) && pristine(world) && !recall(world));
  assert(!assign(world,4) && assign(world,0) && !assign(world,1));
  advance(world,59,false);
  assert(world.readiness==0 && world.remainder==59 && world.patrolSeconds[0]==59);
  advance(world,100,true);
  assert(world.patrolSeconds[0]==59);
  assert(recall(world) && assign(world,2));
  advance(world,61,false);
  assert(world.readiness==2 && !world.remainder && world.patrolSeconds[2]==61);
  advance(world,UINT64_MAX,false);
  assert(world.readiness==maxReadiness && !world.remainder && world.patrolSeconds[2]==UINT64_MAX);
  assert(consumeForHostile(world)==maxReadiness && !world.readiness);
  assert(recall(world) && !pristine(world));
  auto bad=world; bad.leader=4; assert(!valid(bad));
  bad=world; bad.readiness=101; assert(!valid(bad));
  bad=world; bad.remainder=60; assert(!valid(bad));
  bad=world; bad.readiness=100; bad.remainder=1; assert(!valid(bad));
  advance(bad,10,false); assert(consumeForHostile(bad)==0 && bad.remainder==1);

  Memory m;
  tribe::Save legacy; legacy.leader=1; legacy.checksum=legacy.digest();
  auto p=reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"]=Bytes(p,p+sizeof legacy);
  assert(save_migration::run(m,1)==save_migration::Result::Migrated);
  Session initial(m); assert(initial.open(1,true,0,1000,true));
  assert(initial.chooseChief(inner_circle::Archetype::Melee,true)==Outcome::Saved);
  assert(initial.startWork(0,100,true,0,1000,false)==Outcome::Saved);
  // Construct actual GVC8 bytes from the unchanged GVC8 prefix.
  auto &record=m.data.at(chieftain::key);
  record.resize(circleV8RecordSize);
  memcpy(record.data(),"GVC8",4); save_migration::put16(record.data()+4,8);
  save_migration::seal(record.data(),record.size());
  Bytes old8=record;
  auto archive=m.data.at(save_migration::destinationKey);
  Memory failed=m; failed.fail=true;
  Session cannotMigrate(failed); assert(!cannotMigrate.open(1,true,0,1010));
  assert(failed.data.at(chieftain::key)==old8);
  Memory overlap=m;
  overlap.fail=false;
  // Build a valid GVC9 record below before checking overlapping work.
  Session upgraded(m); assert(upgraded.open(1,true,0,1010));
  assert(record.size()==circleRecordSize && !memcmp(record.data(),"GVCX",4));
  assert(upgraded.leaderActivity(0)==Activity::Training && upgraded.leaderRemaining(0)==90);
  assert(m.data.at(save_migration::destinationKey)==archive);
  assert(upgraded.checkpoint(90,1100)==Outcome::Completed);
  assert(upgraded.leaderPractice(0)==1);

  // Validly sealed but invalid extension data must fail closed without writes.
  Bytes good=record;
  for (unsigned kind=0;kind<5;++kind) {
    record=good;
    auto w=record.data()+livingWorldAt;
    if (kind==0) w[0]=4;
    if (kind==1) w[1]=101;
    if (kind==2) w[2]=60;
    if (kind==3) w[3]=1;
    if (kind==4) w[0]=1; // No appointed leader in this fixture.
    save_migration::seal(record.data(),record.size());
    Bytes invalid=record;
    Session rejected(m); assert(!rejected.open(1,true,0,1100));
    assert(record==invalid);
  }
  record=good; record[livingWorldAt]^=1; // CRC failure
  Session corrupt(m); assert(!corrupt.open(1,true,0,1100));
  record=good;
  // A valid patrol is bound to an existing leader and cannot overlap work.
  auto w=record.data()+livingWorldAt; w[0]=0; w[1]=42; w[2]=9;
  save_migration::put32(w+4,123); save_migration::seal(record.data(),record.size());
  Session restored(m); assert(restored.open(1,true,0,1100));
  assert(restored.startWork(0,10,true,0,1100,false)==Outcome::Rejected);
  auto &overlapRecord=overlap.data.at(chieftain::key);
  overlapRecord=good;
  // The GVC8 fixture was taken during training. Preserve its activity prefix.
  memcpy(overlapRecord.data(),old8.data(),circleV8RecordSize-4);
  overlapRecord[livingWorldAt]=0;
  save_migration::seal(overlapRecord.data(),overlapRecord.size());
  Session conflict(overlap); assert(!conflict.open(1,true,0,1000));
}
