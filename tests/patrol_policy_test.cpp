#include "patrol_policy.h"
#include <cassert>
#include <initializer_list>

namespace pp = patrol_policy;
namespace lw = living_world;
using inner_circle::Archetype;

static bool same(const lw::State &a, const lw::State &b) {
  if (a.leader != b.leader || a.readiness != b.readiness || a.remainder != b.remainder)
    return false;
  for (unsigned i=0;i<4;++i) if (a.patrolSeconds[i]!=b.patrolSeconds[i]) return false;
  return true;
}

int main() {
  inner_circle::Roster r;
  lw::State s;
  pp::Context c(r);
  assert(pp::valid(s,c) && !pp::eligible(c,0) && !pp::eligible(c,4));
  assert(!pp::assign(s,c,0) && !pp::recall(s,c) && !pp::advanceRunning(s,c,60));
  r.roles[0]=Archetype::Melee;
  r.roles[1]=Archetype::Ranged; r.followers[0]=7;
  r.roles[2]=Archetype::Magic; r.followers[1]=inner_circle::recruitId(2);
  assert(r.valid() && pp::eligible(c,0) && pp::eligible(c,1) && pp::eligible(c,2));
  assert(!pp::eligible(c,3) && !pp::eligible(c,UINT32_MAX));
  c.busyMask=1u<<1;
  assert(!pp::eligible(c,1) && !pp::canAssign(s,c,1));
  assert(pp::assign(s,c,2) && s.leader==2 && !pp::assign(s,c,0));
  assert(pp::advanceRunning(s,c,59) && s.remainder==59 && s.patrolSeconds[2]==59);
  auto before=s;
  assert(!pp::rotate(s,c,1) && !pp::rotate(s,c,2) && same(s,before));
  assert(pp::rotate(s,c,0) && s.leader==0 && s.patrolSeconds[2]==59);
  assert(pp::advanceRunning(s,c,1) && s.readiness==1 && !s.remainder);
  assert(s.patrolSeconds[0]==1);
  // Other work does not suspend patrol. Tribal fights and all encounter
  // controls lock assignment changes, including while a friendly scene runs.
  for (auto e : {pp::Encounter::Pending,pp::Encounter::Hostile,pp::Encounter::Friendly}) {
    c.encounter=e; before=s;
    assert(!pp::recall(s,c) && !pp::rotate(s,c,2) && !pp::assign(s,c,2));
    assert(same(s,before));
    bool advanced=pp::advanceRunning(s,c,60);
    assert(advanced==(e==pp::Encounter::Friendly));
    if (!advanced) assert(same(s,before));
  }
  c.encounter=pp::Encounter::None; c.tribal=true; before=s;
  assert(!pp::advanceRunning(s,c,600) && !pp::recall(s,c) && same(s,before));
  c.tribal=false;
  assert(pp::recall(s,c) && s.leader==lw::noPatrol);
  before=s;
  assert(!pp::advanceRunning(s,c,UINT64_MAX) && same(s,before));
  c.encounter=pp::Encounter::Pending;
  assert(!pp::assign(s,c,0));
  c.encounter=pp::Encounter::None;
  c.busyMask=0;
  assert(pp::assign(s,c,1));
  assert(pp::advanceRunning(s,c,UINT64_MAX) && s.readiness==100 && !s.remainder);
  assert(s.patrolSeconds[1]==UINT64_MAX);
  assert(pp::advanceRunning(s,c,1) && s.patrolSeconds[1]==UINT64_MAX);
  assert(lw::consumeForHostile(s)==100 && !s.readiness && !s.remainder);
  // A stale or corrupt roster, busy assignment, or invalid enum fails closed.
  before=s; c.busyMask=2;
  assert(!pp::valid(s,c) && !pp::advanceRunning(s,c,60) && !pp::recall(s,c));
  c.busyMask=0x80; assert(!pp::validContext(c));
  c.busyMask=0; c.encounter=static_cast<pp::Encounter>(99);
  assert(!pp::validContext(c) && !pp::rotate(s,c,0));
  c.encounter=pp::Encounter::None;
  r.followers[0]=inner_circle::vacant;
  assert(!pp::valid(s,c) && !pp::recall(s,c));
  r.followers[0]=7; r.roles[1]=Archetype::Melee;
  assert(!pp::validContext(c) && !pp::advanceRunning(s,c,60));
  r.roles[1]=Archetype::Ranged;
  s.leader=4; assert(!pp::valid(s,c) && !pp::assign(s,c,0));
  s=before; s.readiness=101; assert(!pp::valid(s,c));
}
