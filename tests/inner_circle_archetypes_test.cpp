#include "inner_circle_archetypes.h"
#include <cassert>
#include <initializer_list>

int main() {
  using namespace inner_circle;
  using A = Archetype;
  assert(!validArchetype(A::Unchosen));
  assert(!validArchetype(A(255)));
  for (A role : {A::Melee, A::Ranged, A::Stealth, A::Magic}) {
    assert(validArchetype(role));
    A follower = A::Unchosen;
    assert(!confirmArchetype(follower, role, false));
    assert(follower == A::Unchosen);
    assert(!confirmArchetype(follower, A::Unchosen, true));
    assert(!confirmArchetype(follower, A(255), true));
    assert(confirmArchetype(follower, role, true));
    assert(follower == role);
    assert(!confirmArchetype(follower, role, true));
    assert(!confirmArchetype(follower, A::Magic, true));
    assert(follower == role);
  }
  A leaders[4] = {A::Unchosen, A::Unchosen, A::Unchosen, A::Unchosen};
  assert(!confirmLeaderArchetype(leaders, 4, A::Melee, true));
  assert(!confirmLeaderArchetype(leaders, 0, A::Melee, false));
  assert(!confirmLeaderArchetype(leaders, 0, A::Unchosen, true));
  assert(!confirmLeaderArchetype(leaders, 0, A(255), true));
  assert(confirmLeaderArchetype(leaders, 0, A::Magic, true));
  assert(!confirmLeaderArchetype(leaders, 1, A::Magic, true));
  assert(!confirmLeaderArchetype(leaders, 0, A::Melee, true));
  assert(confirmLeaderArchetype(leaders, 2, A::Stealth, true));
  assert(confirmLeaderArchetype(leaders, 1, A::Melee, true));
  assert(confirmLeaderArchetype(leaders, 3, A::Ranged, true));
  assert(leaders[0] == A::Magic && leaders[1] == A::Melee &&
         leaders[2] == A::Stealth && leaders[3] == A::Ranged);
  A corrupt[4] = {A::Melee, A::Melee, A::Unchosen, A::Unchosen};
  assert(!confirmLeaderArchetype(corrupt, 2, A::Ranged, true));
  corrupt[1] = A(255);
  assert(!confirmLeaderArchetype(corrupt, 2, A::Ranged, true));
  assert(corrupt[2] == A::Unchosen);
}
