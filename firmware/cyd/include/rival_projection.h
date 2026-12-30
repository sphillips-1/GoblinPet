#pragma once
#include "rival_snapshot.h"
#include "warband.h"

namespace rival_projection {
// Wire v1 uses these existing stable IDs. Changing them requires a content
// version decision rather than silently changing the meaning of a snapshot.
static_assert(unsigned(inner_circle::Archetype::Melee) == 1 &&
              unsigned(inner_circle::Archetype::Ranged) == 2 &&
              unsigned(inner_circle::Archetype::Stealth) == 3 &&
              unsigned(inner_circle::Archetype::Magic) == 4, "Review rival role IDs");
static_assert(unsigned(warband::CampTier::Bedrolls) == 0 &&
              unsigned(warband::CampTier::Village) == 1 &&
              unsigned(warband::CampTier::Fortified) == 2, "Review rival camp tiers");
// Build a read-only projection from the same warbands and camp tier shown at
// home. Identity and revision come from the caller's provisioned peer state.
// Unactivated or unappointed chiefs cannot participate. Failure leaves out intact.
template<class Session>
inline bool build(const Session &session, uint64_t tribeId, uint32_t revision,
                  rival_snapshot::Snapshot &out) {
  if (!session.ready()) return false;
  rival_snapshot::Snapshot next;
  next.tribeId = tribeId;
  next.revision = revision;
  next.readiness = session.world().readiness;
  uint64_t earned = 0;
  const auto &roster = session.current().circle;
  for (unsigned i = 0; i < rival_snapshot::leaderCount; ++i) {
    const auto band = warband::project(session, i);
    earned = chieftain::sumPractice(earned, band.practice);
    auto &leader = next.leaders[i];
    leader.role = uint8_t(roster.roles[i]);
    leader.power = band.power;
    leader.population = band.population;
    leader.trained = band.trained;
    leader.roles[0] = band.roles.melee;
    leader.roles[1] = band.roles.ranged;
    leader.roles[2] = band.roles.stealth;
    leader.roles[3] = band.roles.magic;
  }
  next.campTier = uint8_t(warband::campTier(earned));
  if (!rival_snapshot::valid(next)) return false;
  out = next;
  return true;
}
} // namespace rival_projection
