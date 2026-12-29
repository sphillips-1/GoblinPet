#include "chieftain_training.h"
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
using inner_circle::Archetype;
using Bytes = std::vector<uint8_t>;

struct PowerCut {};
struct Memory : Store {
  std::map<std::string,Bytes> data;
  bool cut=false, failVerify=false, wrote=false;
  Read read(const char *k,uint8_t *p,size_t cap,size_t &n) override {
    if (failVerify && wrote && !strcmp(k,key)) return Read::Error;
    auto it=data.find(k);
    if (it==data.end()) { n=0; return Read::Missing; }
    n=it->second.size();
    if (n>cap) return Read::Error;
    memcpy(p,it->second.data(),n); return Read::Found;
  }
  bool write(const char *k,const uint8_t *p,size_t n) override {
    data[k]=Bytes(p,p+n); wrote=true;
    if (cut) throw PowerCut{};
    return true;
  }
};

// A genuine GVC4 roster is the starting point. The archive remains untouched.
Memory fixture(uint8_t seat) {
  Memory m; tribe::Save legacy; legacy.leader=seat;
  for (int i=0;i<12;++i) legacy.scouts[i]=40;
  legacy.checksum=legacy.digest();
  auto p=reinterpret_cast<const uint8_t *>(&legacy);
  m.data["a"]=Bytes(p,p+sizeof legacy);
  assert(save_migration::run(m,seat)==save_migration::Result::Migrated);
  auto &archive=m.data.at(save_migration::destinationKey);
  const auto origin=save_migration::get32(archive.data()+archive.size()-4);
  State old; old.mentoring=25;
  for (unsigned i=0;i<4;++i) old.circle.roles[i]=Archetype(i+1);
  for (unsigned i=0;i<3;++i) old.circle.followers[i]=uint8_t(i);
  Bytes record(recordSize); encode(old,seat,origin,record.data()); m.data[key]=record;
  return m;
}

void roleMatrix() {
  for (bool group : {false,true}) for (unsigned skull=1;skull<=3;++skull)
    for (uint8_t die=1;die<=6;++die) {
      const auto base=rollCombat(group,skull,die,25,25,12);
      for (unsigned r=0;r<=4;++r) {
        auto c=rollCombat(group,skull,die,25,25,12,Archetype(r));
        unsigned bonus=r==1 ? 2 : r==2 ? (group ? 2 : 1) :
          r==3 ? (die>=5 ? 3 : die==1 ? 2 : 0) : r==4 ? (group ? 3 : 1) : 0;
        if (r && (r!=3 || die==1 || die>=5)) bonus+=2;
        assert(c.player==base.player+bonus);
        assert(c.enemy==fixedEnemy(group,skull) && c.die==die && c.skulls==skull);
        assert(c.won()==(unsigned(c.player)+die>=c.enemy));
        assert(combatReward(c)==(c.won() ? 4u*skull : 1u));
        auto end=health(c,100);
        assert(c.won() ? end.enemy==0 && end.player>0 : end.player==0 && end.enemy>0);
      }
    }
  CombatSupport support{};
  support.melee=8; support.ranged=2; support.stealth=1; support.magic=3;
  const auto plain=rollCombat(true,2,4,25,25,12,Archetype::Magic);
  const auto supported=rollCombat(true,2,4,25,25,12,Archetype::Magic,support);
  assert(supported.player==plain.player+4 && supported.enemy==plain.enemy);
  const auto duel=rollCombat(false,2,4,25,25,12,Archetype::Magic,support);
  const auto solo=rollCombat(false,2,4,25,25,12,Archetype::Magic);
  assert(duel.player==solo.player && duel.enemy==solo.enemy);
  support.ranged=support.stealth=support.magic=0;
  assert(rollCombat(true,2,4,25,25,12,Archetype::Magic,support).player==plain.player+1);
  CombatSupport counted;
  for (Archetype role : {Archetype::Unchosen,Archetype::Melee,Archetype::Melee,
                         Archetype::Ranged,Archetype::Stealth,Archetype::Magic}) counted.add(role);
  assert(counted.distinct()==4 && counted.melee==2);
  const uint64_t practice[]={0,4,5,19,20,UINT64_MAX};
  const unsigned mastery[]={0,0,1,1,2,2};
  for (unsigned i=0;i<6;++i) {
    assert(passivePower(Archetype::Melee,false,1,counted,practice[i])==2+mastery[i]);
    assert(passivePower(Archetype::Stealth,false,2,counted,practice[i])==0);
    assert(passivePower(Archetype::Stealth,false,5,counted,practice[i])==3+mastery[i]);
    assert(passivePower(Archetype::Stealth,false,1,counted,practice[i])==2+mastery[i]);
    assert(passivePower(Archetype::Unchosen,true,6,counted,practice[i])==4);
  }
}

// GVC5 is the first 1077 bytes of GVC6, with its own header and CRC.
Bytes asV5(const Bytes &current) {
  Bytes old(current.begin(),current.begin()+circleV5RecordSize-4);
  old.resize(circleV5RecordSize);
  memcpy(old.data(),"GVC5",4); save_migration::put16(old.data()+4,5);
  save_migration::seal(old.data(),old.size()); return old;
}
void mixedRoles(Memory &m) {
  auto &record=m.data.at(key);
  // Chief owns 3, 7, 11. Their permanent roles contribute three distinct bonuses.
  const unsigned slots[]={3,7,11};
  const Archetype roles[]={Archetype::Ranged,Archetype::Magic,Archetype::Stealth};
  for (unsigned j=0;j<3;++j) {
    size_t at=circleMembersAt+slots[j]*circleMemberSize;
    record[at+9]=uint8_t(roles[j]);
    record[at+10+unsigned(roles[j])-1]=roleSessions;
  }
  save_migration::seal(record.data(),record.size());
}
void migrationTest() {
  for (uint8_t seat : {1,2}) {
    Memory m=fixture(seat); Session s(m); assert(s.open(seat,true,0,1000));
    assert(s.startCombat(0,true,3,1,true,0,1000)==Outcome::Saved);
    const Combat frozen=s.leaderCombat(0);
    assert(!frozen.won());
    m.data[key]=asV5(m.data.at(key));
    Session migrated(m); assert(migrated.open(seat,true,0,1010));
    assert(m.data.at(key).size()==circleRecordSize);
    assert(migrated.leaderCombat(0).player==frozen.player &&
           migrated.leaderCombat(0).enemy==frozen.enemy && migrated.leaderCombat(0).die==1);
    assert(migrated.checkpoint(260,1270)==Outcome::Completed);
    assert(migrated.leaderResult(0)==CombatResult::WarLost);
    assert(migrated.leaderActivity(0)==Activity::WarRecovery);
    Session reboot(m); assert(reboot.open(seat,true,0,1450));
    assert(!reboot.anyBusy() && reboot.leaderResult(0)==CombatResult::WarLost);
  }
}

void parallelCombatTest() {
  Memory m=fixture(1); Session initial(m); assert(initial.open(1,true,0,1000));
  mixedRoles(m);
  Session s(m); assert(s.open(1,true,0,1000));
  CombatSupport support{}; support.ranged=1; support.magic=1; support.stealth=1;
  const unsigned followers=3+warband::recruitment(s.leaderPractice(0));
  const auto expected=rollCombat(true,3,1,s.leaderPractice(0),s.groupPractice(0),followers,
                                 Archetype::Melee,support);
  assert(s.startCombat(4,false,1,1,true,0,1000)==Outcome::Rejected);
  assert(s.startCombat(0,true,3,1,true,0,1000)==Outcome::Saved);
  assert(s.leaderCombat(0).player==expected.player && s.leaderCombat(0).enemy==expected.enemy);
  assert(s.startCombat(1,true,1,6,true,0,1000)==Outcome::Saved);
  assert(s.startCombat(2,false,3,2,true,0,1000)==Outcome::Saved);
  assert(s.startCombat(3,false,1,6,true,0,1000)==Outcome::Saved);
  assert(s.startSpecialist(2,10,true,0)==Outcome::Rejected);
  assert(s.cancel(1,1)==Outcome::Rejected);
  assert(s.occupiedSlot(3) && s.occupiedSlot(4) && !s.occupiedSlot(5));
  assert(s.checkpoint(90,1090)==Outcome::Completed);
  assert(s.leaderResult(1)==CombatResult::WarWon && !s.leaderBusy(1));
  assert(s.leaderResult(3)==CombatResult::DuelWon && !s.leaderBusy(3));
  assert(s.leaderBusy(0) && s.leaderBusy(2));
  const auto memberBefore=s.followerPractice(4);
  m.cut=true;
  try { s.checkpoint(270,1270); assert(false); } catch (const PowerCut &) {}
  m.cut=false;
  Session reboot(m); assert(reboot.open(1,true,0,1270));
  assert(reboot.leaderResult(0)==CombatResult::WarLost && reboot.leaderResult(2)==CombatResult::DuelLost);
  assert(reboot.leaderActivity(0)==Activity::WarRecovery && reboot.leaderActivity(2)==Activity::DuelRecovery);
  assert(reboot.followerPractice(4)==memberBefore);
  const auto earned=reboot.followerPractice(3);
  const auto fraction=reboot.followerQuarter(3);
  assert(reboot.checkpoint(180,1450)==Outcome::Completed && !reboot.anyBusy());
  Session again(m); assert(again.open(1,true,0,9999));
  assert(again.followerPractice(3)==earned && again.followerQuarter(3)==fraction);
  assert(!again.anyBusy() && !again.occupiedSlot(3));
}

int main() { roleMatrix(); migrationTest(); parallelCombatTest(); }
