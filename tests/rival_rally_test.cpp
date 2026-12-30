#include "rival_rally.h"
#include <assert.h>
#include <initializer_list>

using namespace rival_rally;
using A = chieftain::Activity;
using E = patrol_policy::Encounter;

static Context appointed() {
  Context c;
  using R = inner_circle::Archetype;
  c.roster.roles[0] = R::Melee; c.roster.roles[1] = R::Ranged;
  c.roster.roles[2] = R::Stealth; c.roster.roles[3] = R::Magic;
  c.roster.followers[0] = 0; c.roster.followers[1] = 1; c.roster.followers[2] = 2;
  return c;
}

int main() {
  Context c = appointed();
  Ticket t;
  assert(valid(c) && !valid(t));
  assert(plan(c, 42, 0, t) == Decision::Ready);
  assert(t.id == 42 && t.rallyMask == 15 && !t.workMask && t.patrol == noPatrol && valid(t));
  assert(release(t, c, 42, 0) == Decision::Resume);
  assert(release(t, c, 0, 42) == Decision::AlreadyResumed);
  assert(release(t, c, 0, 41) == Decision::Conflict);
  assert(release(t, c, 43, 42) == Decision::Conflict);
  assert(plan(c, 0, 0, t) == Decision::Invalid && t.id == 42);
  assert(plan(c, 43, 42, t) == Decision::Busy && t.id == 42);
  c.activity[0] = A::Training; c.activity[2] = A::Mentoring; c.patrol = 3;
  assert(plan(c, 43, 0, t) == Decision::Ready);
  assert(t.workMask == 5 && t.patrol == 3 && t.work[0] == A::Training && t.work[2] == A::Mentoring);
  assert(release(t, c, 43, 0) == Decision::Resume);
  c.activity[0] = A::Mentoring;
  assert(release(t, c, 43, 0) == Decision::Conflict);
  c.activity[0] = A::Training; c.patrol = 1;
  assert(release(t, c, 43, 0) == Decision::Conflict);
  c.patrol = 3;
  c.roster.followers[0] = 3;
  assert(release(t, c, 43, 0) == Decision::Conflict);
  c.roster.followers[0] = 0;
  for (auto e : {E::Pending, E::Friendly, E::Hostile}) {
    c.encounter = e;
    assert(plan(c, 44, 0, t) == Decision::Wait && t.id == 43);
    assert(release(t, c, 43, 0) == Decision::Conflict);
  }
  c.encounter = E::None; c.tribal = true;
  assert(plan(c, 44, 0, t) == Decision::Wait);
  c.tribal = false; c.recoveryMask = 2;
  assert(plan(c, 44, 0, t) == Decision::Wait);
  c.recoveryMask = 0;
  for (auto a : {A::Duel, A::Warleading, A::DuelRecovery, A::WarRecovery}) {
    c.activity[1] = a;
    assert(plan(c, 44, 0, t) == Decision::Wait);
  }
  c = appointed(); c.roster.followers[2] = inner_circle::vacant;
  c.roster.roles[3] = inner_circle::Archetype::Unchosen;
  assert(valid(c) && plan(c, 44, 0, t) == Decision::Wait);
  c = appointed(); c.activity[0] = A(255);
  assert(!valid(c) && plan(c, 44, 0, t) == Decision::Invalid);
  c = appointed(); c.activity[1] = A::Training; c.patrol = 1;
  assert(!valid(c));
  c.patrol = noPatrol; c.recoveryMask = 2;
  assert(!valid(c));
  c = appointed(); c.recoveryMask = 0x10;
  assert(!valid(c));
  c.recoveryMask = 0; c.patrol = 4;
  assert(!valid(c));
  c.patrol = noPatrol; c.encounter = E(255);
  assert(!valid(c));
  c = appointed();
  Ticket bad = t; bad.rallyMask = 7;
  assert(!valid(bad) && release(bad, c, 43, 0) == Decision::Invalid);
  bad = t; bad.workMask = 0x80; assert(!valid(bad));
  bad = t; bad.patrol = 0; assert(!valid(bad));
  bad = t; bad.work[1] = A::Training; assert(!valid(bad));
  bad = t; bad.work[0] = A::Duel; assert(!valid(bad));
}
