#include <cassert>
#include <cstdint>
#include <cstdlib>

namespace localCamp {
struct Game { int leader; };
Game game{3};
}

#include "camp_life.h"
#include "camp_care.h"

int main() {
  for (int hour=0; hour<24; ++hour) {
    life::hour=hour;
    bool night=hour<8 || hour>=20;
    assert((life::routine(1)==life::Sleep)==night);
    if(hour==8) assert(life::routine(1)==life::Wake);
#ifdef KING_GAME_146
    assert(!sleepPolicy::scheduled(true));
    assert(life::routine(0)!=life::Sleep);
    assert(life::routine(0)!=life::Wake);
#else
    assert(sleepPolicy::scheduled(true));
    assert(!sleepPolicy::scheduled(false));
    assert((life::routine(0)==life::Sleep)==night);
    if(hour==8) assert(life::routine(0)==life::Wake);
#endif
  }
  assert(!sleepPolicy::shouldDim(false,false,false,59999,60));
  assert(sleepPolicy::shouldDim(false,false,false,60000,60));
  assert(!sleepPolicy::shouldDim(true,false,false,60000,60));
  assert(!sleepPolicy::shouldDim(false,false,false,90000,0));
  assert(!sleepPolicy::shouldDim(false,true,false,29999,60));
  assert(sleepPolicy::shouldDim(false,true,false,30000,0));
  assert(!sleepPolicy::shouldDim(false,true,true,90000,60));
  care::Friend leader;
  leader.react(care::Nap,100,0,3);
#ifdef KING_GAME_146
  assert(leader.behavior(life::Work,100)==life::Work);
#else
  assert(leader.behavior(life::Work,100)==life::Sleep);
#endif
  care::Friend scout;
  scout.react(care::Nap,100,1,3);
  assert(scout.behavior(life::Work,100)==life::Sleep);
}
