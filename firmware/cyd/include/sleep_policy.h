#pragma once
#include <stdint.h>

namespace sleepPolicy {
// King skips scheduled sleep. Idle backlight behavior applies to every profile.
#ifdef KING_GAME_146
constexpr bool scheduledSleep = false;
#else
constexpr bool scheduledSleep = true;
#endif

constexpr bool scheduled(bool due) { return scheduledSleep && due; }
constexpr bool routine(bool due, int slot) { return due && (scheduledSleep || slot != 0); }
// Idle timeout applies to every game profile, including King.
constexpr bool shouldDim(bool dimmed, bool pendingWorld, bool powered,
                         uint32_t elapsed, uint16_t idleSeconds) {
  return !dimmed && !(pendingWorld && powered) &&
         (pendingWorld || idleSeconds) &&
         elapsed >= (pendingWorld ? 30000UL : idleSeconds * 1000UL);
}
}
