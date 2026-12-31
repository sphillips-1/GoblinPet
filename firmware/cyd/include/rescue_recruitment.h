#pragma once
#include "local_tribe.h"

// A rescue is the only source of new individual followers in the King game.
// The caller commits this state and the roster together.
namespace rescue_recruitment {
enum class Phase : uint8_t { Idle, Journey, Captive, Return };
constexpr uint8_t none=0xff;
constexpr uint16_t returnSeconds=15;
struct State {
  Phase phase=Phase::Idle;
  uint8_t target=none;
  uint16_t remaining=0;
  uint8_t rescued[(tribe::slots+7)/8]{};
  bool active() const { return phase!=Phase::Idle; }
  bool has(int i) const { return i>=0 && i<tribe::slots && (rescued[i/8] & (1u<<(i%8))); }
};
inline bool valid(const State &s) {
  if (s.rescued[sizeof(s.rescued)-1] & uint8_t(0xffu << (tribe::slots%8))) return false;
  switch (s.phase) {
    case Phase::Idle: return s.target==none && !s.remaining;
    case Phase::Journey: return s.target<tribe::slots && s.remaining && s.remaining<=750;
    case Phase::Captive: return s.target<tribe::slots && !s.remaining;
    case Phase::Return: return s.target<tribe::slots && s.remaining && s.remaining<=returnSeconds;
  }
  return false;
}
template<class Present>
inline int target(Present present) {
  unsigned party=1;
  for (int i=0;i<tribe::slots;++i) if (present(i)) ++party;
  for (int i=0;i<tribe::slots;++i)
    if (!present(i) && tribe::bosses[i].required<=party) return i;
  return -1;
}
template<class Present>
inline bool start(State &s,Present present) {
  if (s.active()) return false;
  const int i=target(present);
  if (i<0) return false;
  unsigned party=1;
  for (int j=0;j<tribe::slots;++j) if (present(j)) ++party;
  s.target=uint8_t(i); s.phase=Phase::Journey; s.remaining=90+10*(party-1);
  return true;
}
inline bool advance(State &s,uint64_t seconds) {
  if (s.phase!=Phase::Journey && s.phase!=Phase::Return) return false;
  if (seconds<s.remaining) { s.remaining-=uint16_t(seconds); return false; }
  s.remaining=0;
  if (s.phase==Phase::Journey) { s.phase=Phase::Captive; return false; }
  s.rescued[s.target/8]|=uint8_t(1u<<(s.target%8));
  s.phase=Phase::Idle; s.target=none;
  return true;
}
inline bool freeCaptive(State &s) {
  if (s.phase!=Phase::Captive) return false;
  s.phase=Phase::Return; s.remaining=returnSeconds;
  return true;
}
}
