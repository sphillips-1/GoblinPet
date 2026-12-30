#include <cassert>
#include "multiplayer_features.h"

int main() {
  using namespace multiplayer;
  // Exercise policy functions at runtime for host coverage as well as constants.
  volatile uint64_t runtime = 12;
  assert(rivalRadioNeeded(runtime,0));
  assert(matchesRecovery(true,runtime,34,true,12,34));
  assert(canAcknowledge(true,runtime,20,3,true,false));
#if GOBLIN_MULTIPLAYER_ENABLED
  assert(enabled);
  assert(rivalRadioNeeded(0,0));
#else
  assert(!enabled);
  assert(!rivalRadioNeeded(0,0));
#endif
  assert(rivalRadioNeeded(5,0));
  assert(rivalRadioNeeded(0,3));
  assert(matchesRecovery(true,12,34,true,12,34));
  assert(!matchesRecovery(false,12,34,true,12,34));
  assert(!matchesRecovery(true,12,34,false,12,34));
  assert(!matchesRecovery(true,13,34,true,12,34));
  assert(!matchesRecovery(true,12,35,true,12,34));
  assert(!matchesRecovery(true,0,0,true,0,0));
  assert(canAcknowledge(true,2,4,3,true,false));
  assert(canAcknowledge(true,3,4,3,false,true));
  assert(!canAcknowledge(true,3,4,3,true,false));
  assert(!canAcknowledge(true,5,4,3,false,true));
  assert(!canAcknowledge(false,2,4,3,false,true));
  assert(!canAcknowledge(true,0,4,3,false,true));
}
