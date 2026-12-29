#include "warband.h"
#include <assert.h>

struct Fixture {
  chieftain::State state;
  uint64_t credits[4]={0,0,0,0}, follower[tribe::slots]={};
  bool present[tribe::slots]={};
  bool ready() const { return true; }
  const chieftain::State &current() const { return state; }
  uint64_t leaderPractice(unsigned l) const { return credits[l]; }
  bool presentFollower(int s) const { return present[s]; }
  uint64_t followerPractice(int s) const { return follower[s]; }
  inner_circle::Archetype followerRole(int s) const {
    return s==3 ? inner_circle::Archetype::Magic : inner_circle::Archetype::Unchosen;
  }
};
int main() {
  assert(warband::recruitment(0)==0);
  assert(warband::recruitment(4)==0);
  assert(warband::recruitment(5)==1);
  assert(warband::recruitment(14)==1);
  assert(warband::recruitment(15)==2);
  assert(warband::recruitment(UINT64_MAX)==2716375825u);
  assert(warband::campTier(49)==warband::CampTier::Bedrolls);
  assert(warband::campTier(50)==warband::CampTier::Village);
  assert(warband::campTier(200)==warband::CampTier::Fortified);
  Fixture f;
  assert(warband::project(f,0).population==1);
  assert(!warband::project(f,1).population);
  assert(!warband::project(f,4).population);
  f.state.circle.followers[0]=1;
  f.present[1]=f.present[3]=f.present[5]=true;
  f.follower[3]=20; f.credits[0]=5; f.credits[1]=15;
  auto a=warband::project(f,0), b=warband::project(f,1);
  assert(a.population==3 && a.recruits==1 && a.trained==1 && a.roles.magic==1);
  assert(a.practice==25 && b.population==4 && b.recruits==2 && b.practice==15);
  assert(a.power>=chieftain::playerPower(5,0,0));
}
