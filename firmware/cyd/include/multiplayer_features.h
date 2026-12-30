#pragma once
#include <stdint.h>

// Enable explicitly in a build profile only when multiplayer is ready.
#ifndef GOBLIN_MULTIPLAYER_ENABLED
#define GOBLIN_MULTIPLAYER_ENABLED 0
#endif
#if GOBLIN_MULTIPLAYER_ENABLED != 0 && GOBLIN_MULTIPLAYER_ENABLED != 1
#error GOBLIN_MULTIPLAYER_ENABLED must be 0 or 1
#endif

namespace multiplayer {
constexpr bool enabled = GOBLIN_MULTIPLAYER_ENABLED == 1;

// Existing cooperative journals may need the authenticated radio to recover.
constexpr bool rivalRadioNeeded(uint64_t rally, uint64_t counter) {
  return enabled || rally || counter;
}
constexpr bool matchesRecovery(bool cooperative, uint64_t peer, uint64_t transaction,
                               bool pending, uint64_t savedPeer, uint64_t savedTransaction) {
  return cooperative && pending && peer && transaction &&
         peer == savedPeer && transaction == savedTransaction;
}
constexpr bool canAcknowledge(bool confirmation, uint64_t serial, uint64_t counter,
                              uint64_t localSerial, bool originator, bool acknowledged) {
  return confirmation && serial && serial <= counter &&
         (serial != localSerial || (!originator && acknowledged));
}
}
