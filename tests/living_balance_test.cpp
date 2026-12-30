#include "living_encounters.h"
#include "living_defense.h"
#include "living_world.h"
#include <cassert>
#include <cstdio>
int main() {
  using namespace living_encounters;
  State e=initialize(0x3847abcd);
  unsigned hostile=0, friendly=0, legendary=0;
  uint64_t delays=0;
  for (unsigned i=0;i<100000;++i) {
    assert(e.delay>=minDelay && e.delay<=maxDelay);
    delays+=e.delay;
    assert(advance(e,e.delay,false,false,7));
    auto entry=lookup(e.id);
    hostile+=entry.kind==Kind::Hostile;
    friendly+=entry.kind==Kind::Friendly;
    legendary+=entry.trophyBit!=0;
    assert(acknowledge(e,e.serial,15,false));
    if (e.phase==Phase::Hostile) assert(finishHostile(e,e.serial));
    else assert(finishFriendly(e,e.serial).quarters);
  }
  assert(hostile+friendly==100000 && hostile>59000 && hostile<61000);
  assert(legendary>4300 && legendary<5700);
  assert(delays/100000>4400 && delays/100000<4600);
  std::printf("Hostile %u, friendly %u, legendary %u, mean delay %llu seconds\n",
              hostile,friendly,legendary,(unsigned long long)(delays/100000));
  using namespace living_defense;
  uint16_t power[4]={45,45,45,45};
  living_defense::State zero, full;
  assert(begin(zero,living_legendary::EnemyId::Raiders,0,1,0,15,power));
  assert(begin(full,living_legendary::EnemyId::Raiders,100,1,0,15,power));
  assert(!interceptionWon(zero) && interceptionWon(full));
  assert(finishPhase(zero,15,power) && zero.phase==living_defense::Phase::Camp);
  assert(finishPhase(zero,15,power) && won(zero));
  assert(finishPhase(full,15,power) && won(full));
}
