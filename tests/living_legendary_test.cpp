#include "living_legendary.h"
#include <cassert>

using namespace living_legendary;

int main() {
  Records r;
  assert(valid(r) && !trophies(r));
  assert(fixedPower(EnemyId::None)==0 && fixedPower(EnemyId(65535))==0);
  assert(fixedPower(EnemyId::Raiders)==55 && fixedPower(EnemyId::Beast)==70);
  assert(fixedPower(EnemyId::Marauders)==90 && !find(EnemyId::Raiders));
  assert(select(r,0,0)==EnemyId::None);
  assert(unlock(r,{2,2,2}) && !r.unlocked);
  assert(unlock(r,{3,0,0}) && r.unlocked==1);
  assert(select(r,1,0)==EnemyId::None && select(r,12,9)==EnemyId::AshWyrm);
  assert(recordVictory(r,EnemyId::IronColossus)==TrophyId::None);
  assert(recordVictory(r,EnemyId::Raiders)==TrophyId::None);
  assert(recordVictory(r,EnemyId::AshWyrm)==TrophyId::AshScale);
  assert(owns(r,TrophyId::AshScale) && !owns(r,TrophyId::None));
  assert(!owns(r,TrophyId::IronCrest) && trophies(r)==1);
  assert(recordVictory(r,EnemyId::AshWyrm)==TrophyId::AshScale && r.wins[0]==2);
  assert(unlock(r,{0,3,3}) && r.unlocked==7);
  assert(unlock(r,{}) && r.unlocked==7);
  assert(select(r,0,0)==EnemyId::AshWyrm);
  assert(select(r,0,1)==EnemyId::IronColossus);
  assert(select(r,0,2)==EnemyId::MoonStag);
  assert(select(r,0,5)==EnemyId::MoonStag);
  assert(recordVictory(r,EnemyId::IronColossus)==TrophyId::IronCrest);
  assert(recordVictory(r,EnemyId::MoonStag)==TrophyId::MoonAntler);
  assert(trophies(r)==7 && owns(r,TrophyId::IronCrest) && owns(r,TrophyId::MoonAntler));
  assert(!owns(r,TrophyId(65535)));
  for (unsigned i=0;i<legendCount;++i) {
    const Legend &e=catalog(i);
    assert(find(e.enemy)==&e && fixedPower(e.enemy)==e.power);
    for (unsigned j=i+1;j<legendCount;++j) {
      assert(e.enemy!=catalog(j).enemy && e.trophy!=catalog(j).trophy && e.bit!=catalog(j).bit);
    }
  }
  r.wins[2]=UINT32_MAX;
  assert(recordVictory(r,EnemyId::MoonStag)==TrophyId::MoonAntler && r.wins[2]==UINT32_MAX);
  Records bad;
  bad.unlocked=8;
  assert(!valid(bad) && !unlock(bad,{3,3,3}) && !trophies(bad));
  assert(select(bad,0,0)==EnemyId::None && recordVictory(bad,EnemyId::AshWyrm)==TrophyId::None);
  bad=Records{}; bad.wins[1]=1;
  assert(!valid(bad) && !owns(bad,TrophyId::IronCrest));
}
