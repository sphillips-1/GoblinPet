#pragma once

namespace sleepPolicy {
// The King game stays awake. Other profiles retain their existing schedules.
#ifdef KING_GAME_146
constexpr bool automatic = false;
#else
constexpr bool automatic = true;
#endif

constexpr bool scheduled(bool due) { return automatic && due; }
constexpr bool routine(bool due, int slot) { return due && (automatic || slot != 0); }
}
