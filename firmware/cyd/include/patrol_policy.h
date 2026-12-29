#pragma once
#include "inner_circle.h"
#include "living_world.h"

namespace patrol_policy {
// All masks and positions use the four stable Inner Circle positions (0 is
// the chief). Roster maps positions to permanent follower IDs. busyMask
// contains normal work and recovery only, excluding patrol and tribal locks.
enum class Encounter : uint8_t { None, Pending, Friendly, Hostile };
struct Context {
  const inner_circle::Roster &roster;
  uint8_t busyMask;
  bool tribal;
  Encounter encounter;
  Context(const inner_circle::Roster &r, uint8_t busy = 0, bool t = false,
          Encounter e = Encounter::None)
      : roster(r), busyMask(busy), tribal(t), encounter(e) {}
};

inline bool validContext(const Context &c) {
  return c.roster.valid() && !(c.busyMask & 0xf0) &&
    (c.encounter == Encounter::None || c.encounter == Encounter::Pending ||
     c.encounter == Encounter::Friendly || c.encounter == Encounter::Hostile);
}
// Eligibility for patrol, independent of the current standing assignment.
inline bool eligible(const Context &c, unsigned position) {
  return validContext(c) && position < 4 &&
    (position == 0 || c.roster.followers[position-1] != inner_circle::vacant) &&
    inner_circle::validArchetype(c.roster.roles[position]) &&
    !(c.busyMask & (1u << position));
}
// A standing assignment may coexist with tribal combat, which suspends it.
// Reject inconsistent snapshots before changing any state.
inline bool valid(const living_world::State &s, const Context &c) {
  return living_world::valid(s) && validContext(c) &&
    (s.leader == living_world::noPatrol || eligible(c, s.leader));
}
inline bool controlsOpen(const Context &c) {
  return validContext(c) && !c.tribal && c.encounter == Encounter::None;
}
inline bool canAssign(const living_world::State &s, const Context &c, unsigned position) {
  return valid(s,c) && controlsOpen(c) && s.leader == living_world::noPatrol &&
    eligible(c,position);
}
inline bool assign(living_world::State &s, const Context &c, unsigned position) {
  return canAssign(s,c,position) && living_world::assign(s,position);
}
inline bool canRecall(const living_world::State &s, const Context &c) {
  return valid(s,c) && controlsOpen(c) && s.leader != living_world::noPatrol;
}
inline bool recall(living_world::State &s, const Context &c) {
  return canRecall(s,c) && living_world::recall(s);
}
inline bool canRotate(const living_world::State &s, const Context &c, unsigned position) {
  return canRecall(s,c) && s.leader != position && eligible(c,position);
}
// Rotation is atomic in memory and preserves all per-position history and
// shared Readiness. Persist the resulting state with the caller's transaction.
inline bool rotate(living_world::State &s, const Context &c, unsigned position) {
  if (!canRotate(s,c,position)) return false;
  s.leader = uint8_t(position);
  return true;
}
// Supply only elapsed running seconds from the monotonic runtime clock. Never
// pass UTC/offline credit. Split intervals at assignment or lock transitions.
// Pending alerts and hostile/tribal combat suspend accrual. Friendly scenes do
// not suspend a standing patrol. Returns false when invalid or suspended.
inline bool advanceRunning(living_world::State &s, const Context &c, uint64_t seconds) {
  if (!valid(s,c) || s.leader == living_world::noPatrol || c.tribal ||
      c.encounter == Encounter::Pending || c.encounter == Encounter::Hostile)
    return false;
  living_world::advance(s,seconds,false);
  return true;
}
} // namespace patrol_policy
