#pragma once
// Pure policy for a live rally. The session owns the durable lock, clock
// checkpoints, and release transaction. No activity or save is changed here.
#include "chieftain_training.h"

namespace rival_rally {
constexpr uint8_t allWarbands = 0x0f;
constexpr uint8_t noPatrol = living_world::noPatrol;

// Stable Inner Circle positions, as used by the local session. recoveryMask
// covers world-defense recovery in addition to the normal Activity recoveries.
struct Context {
  inner_circle::Roster roster{};
  chieftain::Activity activity[4] = {};
  uint8_t recoveryMask = 0, patrol = noPatrol;
  bool tribal = false;
  patrol_policy::Encounter encounter = patrol_policy::Encounter::None;
};

enum class Decision : uint8_t {
  Invalid, Wait, Ready, Busy, Conflict, Resume, AlreadyResumed
};

// Persist this intent with the caller's unique rally ID before suspending.
// Work remains in its original slot with its remaining time and membership.
// A patrol is a standing assignment, so it remains assigned while suspended.
struct Ticket {
  uint64_t id = 0;
  uint8_t rallyMask = 0, workMask = 0, patrol = noPatrol;
  inner_circle::Roster roster{};
  chieftain::Activity work[4] = {};
};

inline bool isWork(chieftain::Activity a) {
  using A = chieftain::Activity;
  return a == A::Training || a == A::Mentoring;
}
inline bool isCombat(chieftain::Activity a) {
  using A = chieftain::Activity;
  return a == A::Duel || a == A::Warleading || a == A::DuelRecovery || a == A::WarRecovery;
}
inline bool valid(const Context &c) {
  using E = patrol_policy::Encounter;
  if (!c.roster.valid() || (c.recoveryMask & ~allWarbands) ||
      (c.patrol != noPatrol && c.patrol >= 4) ||
      (c.encounter != E::None && c.encounter != E::Pending &&
       c.encounter != E::Friendly && c.encounter != E::Hostile)) return false;
  for (unsigned i = 0; i < 4; ++i) {
    const bool appointed = (!i || c.roster.followers[i-1] != inner_circle::vacant) &&
      inner_circle::validArchetype(c.roster.roles[i]);
    const auto a = c.activity[i];
    if (a != chieftain::Activity::Idle && !isWork(a) && !isCombat(a)) return false;
    if ((!appointed && (a != chieftain::Activity::Idle || (c.recoveryMask & (1u << i)) || c.patrol == i)) ||
        ((c.recoveryMask & (1u << i)) && a != chieftain::Activity::Idle) ||
        (c.patrol == i && a != chieftain::Activity::Idle)) return false;
  }
  return true;
}

// Call after advancing the local session to the current checkpoint. All four
// positions must be appointed. A pending/active encounter, tribal battle,
// normal combat or any recovery blocks the entire rally. Failure leaves out
// unchanged. The caller must allocate IDs uniquely and atomically acquire its
// lock when persisting the ticket; activeId is zero when no rally is active.
inline Decision plan(const Context &c, uint64_t id, uint64_t activeId, Ticket &out) {
  if (!id || !valid(c)) return Decision::Invalid;
  if (activeId) return Decision::Busy;
  if (c.tribal || c.recoveryMask || c.encounter != patrol_policy::Encounter::None)
    return Decision::Wait;
  Ticket t;
  t.id = id; t.rallyMask = allWarbands; t.patrol = c.patrol; t.roster = c.roster;
  for (unsigned i = 0; i < 4; ++i) {
    if (!inner_circle::validArchetype(c.roster.roles[i])) return Decision::Wait;
    const auto a = c.activity[i];
    if (isCombat(a)) return Decision::Wait;
    if (isWork(a)) {
      t.workMask |= uint8_t(1u << i);
      t.work[i] = a;
    }
  }
  out = t;
  return Decision::Ready;
}

inline bool valid(const Ticket &t) {
  if (!t.id || !t.roster.valid() || t.rallyMask != allWarbands || (t.workMask & ~allWarbands) ||
      (t.patrol != noPatrol && t.patrol >= 4) ||
      (t.patrol < 4 && (t.workMask & (1u << t.patrol)))) return false;
  for (unsigned i = 0; i < 4; ++i)
    if (!inner_circle::validArchetype(t.roster.roles[i]) ||
        ((t.workMask & (1u << i)) ? !isWork(t.work[i]) : t.work[i] != chieftain::Activity::Idle))
      return false;
  return true;
}

// Resume only the matching lock and unchanged paused assignments. Commit the
// resume and lastReleasedId together. Replaying after that commit produces
// AlreadyResumed, which must perform no further clock or reward changes.
inline Decision release(const Ticket &t, const Context &c, uint64_t activeId, uint64_t lastReleasedId) {
  if (!valid(t) || !valid(c)) return Decision::Invalid;
  if (!activeId && lastReleasedId == t.id) return Decision::AlreadyResumed;
  if (activeId != t.id || c.tribal || c.recoveryMask ||
      c.encounter != patrol_policy::Encounter::None || c.patrol != t.patrol)
    return Decision::Conflict;
  for (unsigned i = 0; i < 4; ++i) {
    if (c.roster.roles[i] != t.roster.roles[i] ||
        (i && c.roster.followers[i-1] != t.roster.followers[i-1])) return Decision::Conflict;
    if (c.activity[i] != t.work[i]) return Decision::Conflict;
  }
  return Decision::Resume;
}
} // namespace rival_rally
