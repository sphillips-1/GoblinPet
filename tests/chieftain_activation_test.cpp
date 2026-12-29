#include "chieftain_activation.h"
#include <cassert>
#include <map>
#include <string>
#include <vector>

using namespace chief_activation;
using Bytes = std::vector<uint8_t>;
struct PowerLoss {};
struct Memory : Store {
  std::map<std::string, Bytes> data;
  int writes = 0, cutAfter = -1, failAt = -1;
  const char *readError = nullptr;
  Read read(const char *k, uint8_t *p, size_t cap, size_t &n) override {
    if (readError && !strcmp(k, readError)) return Read::Error;
    auto i = data.find(k);
    if (i == data.end()) return Read::Missing;
    n = i->second.size();
    if (n > cap) return Read::Error;
    memcpy(p, i->second.data(), n);
    return Read::Found;
  }
  bool write(const char *k, const uint8_t *p, size_t n) override {
    assert(!strcmp(k, "a") || !strcmp(k, activationKey) || !strcmp(k, chieftain::key) ||
           !strcmp(k, backupKeys[0]) || !strcmp(k, backupKeys[1]) ||
           !strcmp(k, journalKey) || !strcmp(k, destinationKey));
    if (writes == failAt) return false;
    data[k] = Bytes(p, p+n);
    if (++writes == cutAfter) throw PowerLoss{};
    return true;
  }
  template<typename T> void put(const char *key, const T &value) {
    auto p = reinterpret_cast<const uint8_t *>(&value);
    data[key] = Bytes(p,p+sizeof value);
  }
};
Memory fixture(uint8_t seat, tribe::Phase phase = tribe::Home, danger::Phase dangerPhase = danger::Quiet) {
  Memory m;
  tribe::Save game;
  game.leader = seat; game.revision = 50; game.format = 2; game.gold = 600;
  game.phase = phase;
  game.scouts[0] = phase == tribe::Journey || phase == tribe::Battle ? 40 | tribe::lost : 40;
  game.scouts[1] = 40;
  game.scouts[3] = 40 | tribe::lost;
  game.checksum = game.digest();
  m.put("a",game);
  --game.revision; game.checksum = game.digest(); m.put("b",game);
  danger::Event event; event.phase = dangerPhase;
  if (dangerPhase >= danger::Attack) { event.count = 1; event.slots[0] = 1; }
  if (dangerPhase == danger::Rescue) event.deadline = 1700001234;
  m.put("danger1",event);
  m.data["care1"] = {1,2,3}; m.data["friends1"] = {4,5}; m.data["badges-v1"] = {6};
  m.data["wifi"] = {7}; m.data["cyd-ota"] = {8};
  return m;
}
void unchanged(const Memory &m, const std::map<std::string,Bytes> &before) {
  for (const auto &pair : before) assert(m.data.at(pair.first) == pair.second);
}
int main() {
  for (uint8_t seat : {1,2}) {
    auto m = fixture(seat); const auto before = m.data;
    Activation a(m);
    assert(a.inspect(seat) == Mode::Legacy);
    assert(!a.open(seat,false,0) && !m.writes);
    assert(a.open(seat,true,0,1700000000));
    assert(a.mode() == Mode::Active && a.training.ready() && m.writes == 8);
    unchanged(m,before);
    assert(a.training.start(trainingSeconds,true,0,1700000000) == chieftain::Outcome::Saved);
    assert(a.training.start(trainingSeconds,true,1,1700000001) == chieftain::Outcome::Rejected);
    assert(a.training.checkpoint(15,1700000015) == chieftain::Outcome::Saved);
    Activation reboot(m);
    assert(reboot.inspect(seat) == Mode::Active);
    assert(reboot.open(seat,false,10,1700000301));
    assert(reboot.training.current().practice == 1);
    Activation again(m);
    assert(again.open(seat,false,11,1700000302) && again.training.current().practice == 1);
    unchanged(m,before);
    m.data.erase(chieftain::key);
    Activation missing(m);
    assert(!missing.open(seat,false,0) && missing.mode() == Mode::Blocked);
  }
  // Upgrade an already-Active v1 save through the actual activation gate.
  for (uint8_t seat : {1,2}) {
    auto m=fixture(seat); auto before=m.data;
    Activation activated(m); assert(activated.open(seat,true,0));
    auto &v1=m.data[chieftain::key]; v1.resize(chieftain::legacyRecordSize);
    memcpy(v1.data(),"GVC1",4); put16(v1.data()+4,1);
    v1[7]=uint8_t(chieftain::Activity::Training);
    chieftain::put64(v1.data()+12,9);
    put32(v1.data()+20,60); put32(v1.data()+24,30);
    chieftain::put64(v1.data()+28,5000); seal(v1.data(),v1.size());
    Activation reboot(m); assert(reboot.open(seat,false,0,5010));
    assert(reboot.training.current().practice==9 && reboot.training.current().remaining==20);
    assert(reboot.training.checkpoint(20,5030)==chieftain::Outcome::Completed);
    assert(reboot.training.start(60,true,20,5030,chieftain::Activity::Mentoring)==chieftain::Outcome::Saved);
    assert(reboot.training.occupied(1) && reboot.training.occupied(2));
    assert(!reboot.training.occupied(3) && !reboot.training.occupied(4));
    assert(reboot.training.checkpoint(80,5090)==chieftain::Outcome::Completed);
    assert(reboot.training.followerPractice(0)==1 && reboot.training.followerPractice(1)==1);
    assert(!reboot.training.followerPractice(2) && !reboot.training.followerPractice(3));
    assert(reboot.training.current().leaderPractice()==11);
    // A genuine GVC3 record upgrades through the Active gate, preserving the
    // battle snapshot and exactly-once progression across a reboot.
    assert(reboot.training.startCombat(true,1,6,true,80,5090)==chieftain::Outcome::Saved);
    auto combat=reboot.training.current().combat;
    auto &v3=m.data[chieftain::key];
    v3.resize(chieftain::combatRecordSize);
    memcpy(v3.data(),"GVC3",4); put16(v3.data()+4,3); seal(v3.data(),v3.size());
    Activation mid(m); assert(mid.open(seat,false,0,5100));
    assert(m.data[chieftain::key].size()==chieftain::circleRecordSize);
    assert(mid.training.current().circle.pristine());
    assert(mid.training.current().remaining==80 && mid.training.current().combat.die==combat.die);
    assert(mid.training.occupied(1) && mid.training.occupied(2) && !mid.training.occupied(3));
    Activation end(m); assert(end.open(seat,false,0,6000));
    assert(!end.training.current().busy() && end.training.current().warCredit==4);
    assert(end.training.current().leaderPractice()==12 && end.training.followerPractice(0)==2);
    Activation again(m); assert(again.open(seat,false,0,7000) && again.training.current().warCredit==4);
    unchanged(m,before);
  }
  // Fresh installs use the existing seat and pristine roster; an orphaned
  // record or nonempty gameplay namespace may never be mistaken for fresh.
  for (uint8_t seat : {1,2}) {
    Memory m; tribe::Save game; int bank=-1;
    assert(!loadLegacy(m,seat,game,bank,false));
    assert(loadLegacy(m,seat,game,bank,true) && game.leader == seat && game.party()==1 && bank==0);
    Activation a(m);
    assert(a.open(seat,true,0) && a.training.current().practice==0);
  }
  Memory damaged; damaged.data["care1"]={0}; tribe::Save game; int bank;
  assert(!loadLegacy(damaged,1,game,bank,true));
  damaged.data.clear(); damaged.failAt=0;
  assert(!loadLegacy(damaged,1,game,bank,true));
  // Any old in-flight activity or actionable warning must finish normally.
  for (auto phase : {tribe::Journey,tribe::Battle,tribe::Return}) {
    auto m=fixture(1,phase); Activation a(m);
    assert(!a.open(1,true,0) && !m.writes);
  }
  for (auto phase : {danger::Warning,danger::Attack,danger::Missing,danger::Rescue}) {
    auto m=fixture(2,tribe::Home,phase); Activation a(m);
    assert(!a.open(2,true,0) && !m.writes);
  }
  // Every durable write can lose power. Recovery resumes from the marker,
  // never returns to the legacy writer or creates a second initialized chief.
  for (int cut=1; cut<=8; ++cut) {
    auto m=fixture(1); auto before=m.data; m.cutAfter=cut;
    Activation a(m);
    try { a.open(1,true,0); assert(false); } catch (const PowerLoss &) {}
    m.cutAfter=-1;
    Activation reboot(m);
    assert(reboot.inspect(1)==(cut==8?Mode::Active:Mode::Prepared));
    assert(reboot.open(1,false,0) && reboot.training.current().practice==0);
    unchanged(m,before);
  }
  for (int failure=0; failure<8; ++failure) {
    auto m=fixture(2); auto before=m.data; m.failAt=failure; Activation a(m);
    assert(!a.open(2,true,0) && a.mode()==Mode::Blocked);
    m.failAt=-1; Activation reboot(m);
    assert(reboot.inspect(2)==(failure==0?Mode::Legacy:Mode::Prepared));
    assert(reboot.open(2,failure==0,0));
    unchanged(m,before);
  }
  auto m=fixture(1); Activation a(m); assert(a.open(1,true,0));
  auto active=m.data;
  for (auto key : {activationKey, "a", "danger1", "mig-j", "tribe3", chieftain::key}) {
    m.data=active;
    m.data[key][0]^=1;
    Activation bad(m); assert(!bad.open(1,false,0));
  }
  m.data=active; m.data.erase(activationKey);
  assert(a.inspect(1)==Mode::Blocked);
  m.data=active; assert(a.inspect(2)==Mode::Blocked);
  m.data=active; m.readError="danger1"; assert(!a.open(1,false,0));
  m.readError=nullptr; m.data["danger1"]={0}; assert(!a.open(1,false,0));
  // A prepared journal must never admit a progressed chief.
  m.data=active; m.data[activationKey][5]=1; seal(m.data[activationKey].data(),activationSize);
  assert(a.open(1,false,0)); // valid pristine record reused
  assert(a.training.start(60,true,0)==chieftain::Outcome::Saved);
  m.data[activationKey][5]=1; seal(m.data[activationKey].data(),activationSize);
  assert(!a.open(1,false,0));

  m.data=active;
  m.data[activationKey][5]=1; seal(m.data[activationKey].data(),activationSize);
  auto &record=m.data[chieftain::key];
  chieftain::put64(record.data()+36,1); seal(record.data(),record.size());
  assert(!a.open(1,false,0)); // progressed mentoring cannot be a prepared record

  for (int offset : {44,52}) {
    m.data=active;
    m.data[activationKey][5]=1; seal(m.data[activationKey].data(),activationSize);
    auto &combatRecord=m.data[chieftain::key];
    chieftain::put64(combatRecord.data()+offset,1); seal(combatRecord.data(),combatRecord.size());
    assert(!a.open(1,false,0)); // even a fractional combat credit is progress
  }

  // Public gameplay-only danger test (the original renderer test requires art).
  tribe::Save roster; roster.leader=1;
  danger::Event event;
  auto roll = +[]() -> uint32_t { return 2; };
  event.calendar(1,72000,1);
  event.start(roster,roll);
  assert(event.phase == danger::Warning && handoff(roster,event,true));
  roster.scouts[0]=tribe::lost|40;
  for (int i=1;i<7;++i) roster.scouts[i]=40;
  assert(!handoff(roster,event,true));
  event.start(roster,roll);
  assert(event.phase==danger::Attack && event.count==3 && event.valid(roster));
  assert(!event.captured(0) && event.captured(event.slots[0]));
  event.finish();
  event.calendar(1,86399,1);
  assert(event.phase==danger::Quiet && handoff(roster,event,true));
  event.calendar(2,0,1);
  assert(event.first>=7*3600 && event.second>event.first);
  event.calendar(2,event.first,1);
  assert(event.phase==danger::Warning);
  event.finish();
  event.calendar(2,event.first,1);
  assert(event.phase==danger::Warning && !event.first);
  event.finish();
  event.calendar(1,0,0);
  assert(event.phase==danger::Quiet);
  Clock clock;
  assert(!clock.sample(0,1700000000,false));
  assert(!clock.sample(0,0,true));
  assert(!clock.sample(0,1700000000,true));
  assert(!clock.sample(1,1700000001,true));
  assert(clock.sample(2,1700000002,true)==1700000002);
  assert(!clock.sample(3,1800000000,true)); // discontinuity
  assert(!clock.sample(4,1800000001,true));
  assert(clock.sample(5,1800000002,true));
  assert(!clock.sample(6,1700000000,true)); // rollback
  assert(!clock.sample(7,4200000000ULL,true));
  assert(!clock.sample(8,1700000000,false));
  chieftain::State s; s.duration=s.remaining=300;
  assert(remaining(s,30)==270 && remaining(s,300)==0);
  assert(progress(s,270)==10 && progress(s,301)==0);
  assert(!checkpointDue(280,14,false) && checkpointDue(280,15,false));
  assert(checkpointDue(0,1,false) && checkpointDue(280,1,true));
  assert(duration(s,false)==trainingSeconds && duration(s,true)==mentoringSeconds);
  s.practice=10; s.mentoring=5;
  assert(duration(s,false)<trainingSeconds && duration(s,true)<mentoringSeconds);
}
