#include "chieftain_activation.h"
#include <assert.h>
#include <map>
#include <string>
#include <vector>
#include <stdio.h>

using namespace chief_save;
using Bytes = std::vector<uint8_t>;
struct Cut {};
struct Memory : Store {
  std::map<std::string, Bytes> data;
  int writes = 0, cutAt = -1;
  const char *badRead = nullptr, *badWrite = nullptr;
  Read read(const char *key, uint8_t *out, size_t cap, size_t &n) override {
    if (badRead && !strcmp(key,badRead)) return Read::Error;
    auto it=data.find(key);
    if (it==data.end()) return Read::Missing;
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(out,it->second.data(),n); return Read::Found;
  }
  bool write(const char *key,const uint8_t *p,size_t n) override {
    assert(strcmp(key,"a") && strcmp(key,"b") && strcmp(key,"danger1"));
    if (badWrite && !strcmp(key,badWrite)) return false;
    data[key]=Bytes(p,p+n);
    if (++writes==cutAt) throw Cut{};
    return true;
  }
};
tribe::Save legacy(int seat) {
  tribe::Save s; s.leader=seat; s.format=2; s.gold=432; s.revision=9;
  s.scouts[0]=40; s.scouts[2]=40|tribe::lost;
  s.checksum=s.digest(); return s;
}
Memory fixture(const tribe::Save &s) {
  Memory m; auto p=reinterpret_cast<const uint8_t *>(&s);
  m.data["a"]=Bytes(p,p+sizeof s); m.data["danger1"]={1,2}; m.data["wifi"]={3};
  return m;
}
int main() {
  for (uint8_t seat : {1,2}) {
    auto old=legacy(seat); Memory m=fixture(old); auto original=m.data;
    Manager manager(m);
    assert(manager.open(seat,old,false,0)==Activation::Deferred && !m.writes);
    auto away=old; away.phase=tribe::Journey; away.target=2; away.checksum=away.digest();
    assert(manager.open(seat,away,true,0)==Activation::Deferred && !m.writes);
    assert(manager.open(3,old,true,0)==Activation::Blocked);
    assert(manager.open(seat,old,true,0)==Activation::Active && manager.active());
    assert(manager.game().gold==0 && manager.game().scouts[2]==old.scouts[2]);
    assert(manager.training().current().practice==0);
    assert(manager.training().start(120,true,10,5000)==chieftain::Outcome::Saved);
    auto next=manager.game(); next.gold=25;
    assert(manager.commit(next) && manager.game().gold==25 && manager.game().revision==10);
    next=manager.game(); next.gold=50;
    assert(manager.commit(next) && manager.game().revision==11);
    Manager boot(m);
    assert(boot.open(seat,old,false,0,5030)==Activation::Active);
    assert(boot.game().gold==50 && boot.training().current().remaining==90);
    assert(boot.training().checkpoint(90,5120)==chieftain::Outcome::Completed);
    for (const auto &entry: original) assert(m.data.at(entry.first)==entry.second);
    // A changed legacy bank indicates an unsupported downgrade or external writer.
    m.data["a"][0]^=1;
    Manager changed(m); assert(changed.open(seat,old,true,0)==Activation::Blocked);
  }
  auto old=legacy(1);
  Memory full=fixture(old); Manager first(full);
  assert(first.open(1,old,true,0)==Activation::Active);
  int steps=full.writes;
  for (int cut=1; cut<=steps; ++cut) {
    Memory m=fixture(old); m.cutAt=cut;
    try { Manager interrupted(m); interrupted.open(1,old,true,0); assert(false); }
    catch (Cut &) {}
    m.cutAt=-1; Manager recovered(m);
    assert(recovered.open(1,old,true,0)==Activation::Active);
    assert(recovered.game().gold==0 && recovered.training().current().practice==0);
  }
  Memory failed=fixture(old); failed.badWrite="act3"; Manager fail(failed);
  assert(fail.open(1,old,true,0)==Activation::Blocked && !fail.active());
  failed.badWrite=nullptr; assert(fail.open(1,old,true,0)==Activation::Active);
  failed.badWrite="live3-b"; auto next=fail.game(); next.gold=1;
  assert(!fail.commit(next) && !fail.active());
  failed.badWrite=nullptr; Manager again(failed);
  assert(again.open(1,old,true,0)==Activation::Active && again.game().gold==0);
  failed.data["live3-a"].back()^=1; Manager corrupt(failed);
  assert(corrupt.open(1,old,true,0)==Activation::Blocked);
  Memory missing=full; missing.data.erase("chief1"); Manager noChief(missing);
  assert(noChief.open(1,old,true,0)==Activation::Blocked);
  missing=full; missing.data.erase("live3-a"); Manager noLive(missing);
  assert(noLive.open(1,old,true,0)==Activation::Blocked);
  Memory orphan=fixture(old); orphan.data["chief1"]={1}; Manager orphaned(orphan);
  assert(orphaned.open(1,old,false,0)==Activation::Blocked);
  Memory io=fixture(old); io.badRead="act3"; Manager unreadable(io);
  assert(unreadable.open(1,old,true,0)==Activation::Blocked && !io.writes);
  // Delayed clock sync credits only the powered-off interval once.
  Memory clock=fixture(old); Manager a(clock);
  assert(a.open(1,old,true,0)==Activation::Active);
  assert(a.training().start(120,true,0,5000)==chieftain::Outcome::Saved);
  Manager b(clock); assert(b.open(1,old,true,100)==Activation::Active);
  assert(b.training().checkpoint(110)==chieftain::Outcome::Saved);
  assert(b.training().synchronize(120,5040)==chieftain::Outcome::Saved);
  assert(b.training().current().remaining==80);
  assert(b.training().synchronize(121,5041)==chieftain::Outcome::Rejected);
  assert(b.training().remainingAt(130)==70);
  puts("Chieftain activation and recovery fixtures passed");
}
