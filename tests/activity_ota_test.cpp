#include "activity_ota.h"
#include <cassert>
#include <map>
#include <string>
#include <vector>

using namespace activity_ota;
struct Memory : Store {
  std::map<std::string,std::vector<uint8_t>> data;
  bool failWrite=false, failRead=false;
  int writes=0;
  Read read(const char *k,uint8_t *p,size_t cap,size_t &n) override {
    if(failRead) return Read::Error;
    auto i=data.find(k);
    if(i==data.end()) return Read::Missing;
    n=i->second.size();
    if(n>cap) return Read::Error;
    memcpy(p,i->second.data(),n);
    return Read::Found;
  }
  bool write(const char *k,const uint8_t *p,size_t n) override {
    assert(!strcmp(k,key));
    if(failWrite) return false;
    ++writes; data[k]={p,p+n}; return true;
  }
};

int main(){
  for (uint8_t seat : {1,2}) {
    tribe::Save game; game.leader=seat; game.revision=100; game.scouts[0]=40;
    game.checksum=game.digest();
    danger::Event event; event.finish();
    Memory store; Elapsed elapsed;
    assert(!timed(game,event));
    assert(checkpoint(store,game,event,500,0,0) && !store.writes);
    assert(restore(store,game,event,elapsed)==Restore::Missing);
    event.phase=danger::Rescue; event.count=1; event.slots[0]=0; event.deadline=1700000200;
    auto original=event;
    assert(restore(store,game,event,elapsed)==Restore::Missing);
    assert(checkpoint(store,game,event,250000,100,20000));
    assert(restore(store,game,event,elapsed)==Restore::Restored);
    assert(elapsed.journey==0 && elapsed.danger==230000 && !memcmp(&event,&original,sizeof event));
    // Old deadline and captives are unchanged. Reboot preserves only elapsed
    // time known at checkpoint; normal play resumes using the original event.
    uint32_t rebootNow=100, phaseAt=rebootNow-elapsed.danger;
    assert(rebootNow-phaseAt==230000);
    event.finish();
    assert(restore(store,game,event,elapsed)==Restore::Missing);
    // Every dungeon phase retains elapsed without touching phase, slot or gold.
    for (auto phase : {tribe::Journey, tribe::Battle, tribe::Return}) {
      game.phase=phase; game.target=0;
      game.scouts[0]=phase==tribe::Return?40:40|tribe::lost;
      game.revision++; game.checksum=game.digest();
      auto saved=game;
      assert(checkpoint(store,game,event,50,UINT32_MAX-100,0));
      assert(restore(store,game,event,elapsed)==Restore::Restored && elapsed.journey==151);
      assert(!memcmp(&game,&saved,sizeof game));
      assert(checkpoint(store,game,event,game.duration()+100,0,0));
      assert(restore(store,game,event,elapsed)==Restore::Restored && elapsed.journey==game.duration());
      ++game.revision; game.checksum=game.digest();
      assert(restore(store,game,event,elapsed)==Restore::Stale);
    }
    game.phase=tribe::Home; game.checksum=game.digest();
    event.phase=danger::Attack; event.count=1; event.slots[0]=0;
    assert(checkpoint(store,game,event,30000,0,0));
    assert(restore(store,game,event,elapsed)==Restore::Restored && elapsed.danger==attackMs);
    auto bytes=store.data[key];
    store.data[key][0]^=1;
    assert(restore(store,game,event,elapsed)==Restore::Error);
    store.data[key]=bytes;
    put32(store.data[key].data()+24,attackMs+1);
    seal(store.data[key].data(),size);
    assert(restore(store,game,event,elapsed)==Restore::Error);
    store.data[key]=bytes;
    store.failRead=true;
    assert(restore(store,game,event,elapsed)==Restore::Error);
    assert(!checkpoint(store,game,event,100,0,0));
    store.failRead=false; store.failWrite=true;
    assert(!checkpoint(store,game,event,100,0,0));
    event.count=0;
    assert(!checkpoint(store,game,event,100,0,0));
  }
}
