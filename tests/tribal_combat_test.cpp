#include "tribal_combat.h"
#include <assert.h>
using namespace tribal_combat;
int main() {
  State s;
  const uint16_t weak[4] = {10,10,10,10}, strong[4] = {30,30,30,30};
  assert(valid(s));
  assert(!start(s,weak,7,1,1));
  assert(!start(s,weak,15,0,1));
  assert(!start(s,weak,15,1,7));
  assert(start(s,weak,15,1,1));
  assert(!start(s,strong,15,3,6));
  assert(!advance(s,119).quarters && s.remaining == 1);
  assert(advance(s,1).quarters == 1 && s.phase == Phase::Recovering);
  assert(!advance(s,239).quarters && s.remaining == 1);
  assert(!advance(s,1).quarters && s.phase == Phase::Idle && valid(s));
  assert(!advance(s,1000).quarters);
  assert(start(s,strong,15,3,1));
  assert(advance(s,1000).quarters == 12 && s.result == Result::Won && valid(s));
  assert(start(s,weak,15,2,1));
  assert(advance(s,1000).quarters == 1 && s.phase == Phase::Idle);
  s.fight.enemy = 1;
  assert(!valid(s) && !advance(s,1000).quarters);
  const uint16_t zero[4] = {1,1,0,1};
  State fresh;
  assert(!start(fresh,zero,15,1,1));
}
