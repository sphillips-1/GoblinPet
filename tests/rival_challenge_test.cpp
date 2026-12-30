#include "rival_challenge.h"
#include <assert.h>
#include <stdint.h>

using namespace rival_challenge;

int main() {
  Snapshot s;
  assert(!valid(s) && resolve(s) == Outcome::Invalid);
  for (unsigned a = 1; a <= 6; ++a) {
    for (unsigned b = 1; b <= 6; ++b) {
      assert(freeze(Mode::Friendly, 1, UINT32_MAX, a, b, s));
      assert(s.firstPower == friendlyPower && s.secondPower == friendlyPower);
      assert(resolve(s) == (a == b ? Outcome::Draw : a > b ? Outcome::First : Outcome::Second));
      assert(freeze(Mode::Tribal, 100, 100, a, b, s));
      assert(resolve(s) == (a == b ? Outcome::Draw : a > b ? Outcome::First : Outcome::Second));
    }
  }
  assert(freeze(Mode::Tribal, 100, 102, 3, 1, s));
  assert(resolve(s) == Outcome::Draw);
  assert(freeze(Mode::Tribal, 100, 102, 1, 1, s));
  assert(resolve(s) == Outcome::Second);
  assert(freeze(Mode::Tribal, UINT32_MAX, UINT32_MAX - 1, 6, 6, s));
  assert(resolve(s) == Outcome::First);
  // Reject malformed input without replacing a previously frozen result.
  assert(!freeze(Mode(255), 1, 1, 1, 1, s));
  assert(!freeze(Mode::Friendly, 0, 1, 1, 1, s));
  assert(!freeze(Mode::Tribal, 1, 0, 1, 1, s));
  assert(!freeze(Mode::Tribal, 1, 1, 0, 1, s));
  assert(!freeze(Mode::Tribal, 1, 1, 1, 7, s));
  assert(resolve(s) == Outcome::First);
  s.mode = Mode(255);
  assert(resolve(s) == Outcome::Invalid);
  s.mode = Mode::Friendly;
  assert(resolve(s) == Outcome::Invalid);
  s.firstPower = s.secondPower = friendlyPower;
  s.firstDie = 0;
  assert(resolve(s) == Outcome::Invalid);
  s.firstDie = 1;
  s.secondDie = 7;
  assert(resolve(s) == Outcome::Invalid);
}
