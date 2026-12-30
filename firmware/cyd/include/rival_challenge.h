#pragma once
#include <stdint.h>

namespace rival_challenge {

// Competition is a pure comparison. It never changes a tribe, grants practice,
// or starts recovery. The caller owns invitations, dice and persistence.
enum class Mode : uint8_t { Friendly, Tribal };
enum class Outcome : uint8_t { Invalid, Draw, First, Second };

// Friendly contests use the same baseline for both tribes. Only the two
// independent d6 rolls can separate them. Tribal contests use the frozen sum
// of the participating warbands' projected power, plus each tribe's roll.
constexpr uint32_t friendlyPower = 50;
struct Snapshot {
  Mode mode = Mode::Friendly;
  uint32_t firstPower = 0, secondPower = 0;
  uint8_t firstDie = 0, secondDie = 0;
};

inline bool valid(const Snapshot &s) {
  if (!s.firstPower || !s.secondPower || s.firstDie < 1 || s.firstDie > 6 ||
      s.secondDie < 1 || s.secondDie > 6) return false;
  if (s.mode == Mode::Friendly)
    return s.firstPower == friendlyPower && s.secondPower == friendlyPower;
  return s.mode == Mode::Tribal;
}

// Build once when both participants agree. Retain this snapshot to replay a
// result after reconnect without rerolling or using newly earned power. Invalid
// inputs leave the output untouched. Actual powers must be nonzero even for
// Friendly contests so an absent tribe cannot be entered as a participant.
inline bool freeze(Mode mode, uint32_t firstPower, uint32_t secondPower,
                   unsigned firstDie, unsigned secondDie, Snapshot &out) {
  if ((mode != Mode::Friendly && mode != Mode::Tribal) || !firstPower || !secondPower ||
      firstDie < 1 || firstDie > 6 || secondDie < 1 || secondDie > 6) return false;
  Snapshot next;
  next.mode = mode;
  next.firstPower = mode == Mode::Friendly ? friendlyPower : firstPower;
  next.secondPower = mode == Mode::Friendly ? friendlyPower : secondPower;
  next.firstDie = uint8_t(firstDie);
  next.secondDie = uint8_t(secondDie);
  out = next;
  return true;
}

inline Outcome resolve(const Snapshot &s) {
  if (!valid(s)) return Outcome::Invalid;
  const uint64_t first = uint64_t(s.firstPower) + s.firstDie;
  const uint64_t second = uint64_t(s.secondPower) + s.secondDie;
  if (first == second) return Outcome::Draw;
  return first > second ? Outcome::First : Outcome::Second;
}

} // namespace rival_challenge
