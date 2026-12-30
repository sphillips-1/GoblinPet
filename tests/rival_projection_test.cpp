#include "rival_projection.h"
#include "living_world.h"
#include <assert.h>

struct Fixture {
  chieftain::State state;
  living_world::State living;
  bool active = true;
  bool ready() const { return active; }
  const chieftain::State &current() const { return state; }
  const living_world::State &world() const { return living; }
  uint64_t leaderPractice(unsigned l) const { return l ? 15 : 50; }
  bool presentFollower(int slot) const { return slot == 2 || slot == 3; }
  uint64_t followerPractice(int) const { return 20; }
  inner_circle::Archetype followerRole(int slot) const {
    return slot == 2 ? inner_circle::Archetype::Magic : inner_circle::Archetype::Unchosen;
  }
};

int main() {
  Fixture f;
  rival_snapshot::Snapshot s;
  assert(!rival_projection::build(f, 1, 1, s)); // Chief has no chosen role.
  f.state.circle.roles[0] = inner_circle::Archetype::Melee;
  f.state.circle.roles[1] = inner_circle::Archetype::Ranged;
  f.state.circle.followers[0] = 3;
  f.living.readiness = 72;
  assert(rival_projection::build(f, 7, 4, s));
  assert(s.tribeId == 7 && s.revision == 4 && s.readiness == 72 && s.campTier == 1);
  assert(s.leaders[0].role == 1 && s.leaders[0].population == 6);
  assert(s.leaders[0].trained == 1 && s.leaders[0].roles[3] == 1);
  assert(s.leaders[1].role == 2 && s.leaders[1].population == 3);
  assert(!s.leaders[2].role && !s.leaders[2].population);
  uint8_t bytes[rival_snapshot::wireSize];
  assert(rival_snapshot::encode(s, bytes, sizeof(bytes)));
  assert(!rival_projection::build(f, 0, 4, s) && s.tribeId == 7);
  assert(!rival_projection::build(f, 7, 0, s) && s.revision == 4);
  f.living.readiness = 101;
  assert(!rival_projection::build(f, 7, 5, s) && s.readiness == 72);
  f.active = false;
  assert(!rival_projection::build(f, 7, 5, s));
}
