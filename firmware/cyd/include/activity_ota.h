#pragma once
// A legacy activity's phase/target and rewards already persist in a/b and
// danger1. This separate record preserves elapsed monotonic phase time at
// an authenticated OTA boundary without changing either source save.
#include "save_migration.h"
#include "camp_danger.h"

namespace activity_ota {
using namespace save_migration;
constexpr const char *key = "ota-time1";
constexpr size_t size = 32;
constexpr uint32_t attackMs = 10000, rescueMs = danger::rescueSeconds * 1000;
enum class Restore { Missing, Stale, Restored, Error };
struct Elapsed {
  uint32_t journey, danger;
  Elapsed(uint32_t j=0, uint32_t d=0) : journey(j), danger(d) {}
};
inline uint32_t dangerDuration(const danger::Event &event) {
  return event.phase == danger::Attack ? attackMs :
         event.phase == danger::Rescue ? rescueMs : 0;
}
inline uint32_t bounded(uint32_t elapsed, uint32_t duration) {
  return elapsed < duration ? elapsed : duration;
}
inline bool timed(const tribe::Save &game, const danger::Event &event) {
  return game.phase != tribe::Home || dangerDuration(event) != 0;
}
inline Elapsed capture(const tribe::Save &game, const danger::Event &event,
                       uint32_t now, uint32_t started, uint32_t phaseAt) {
  return {bounded(now-started, game.duration()),
          bounded(now-phaseAt, dangerDuration(event))};
}
inline void encode(uint8_t *p, const tribe::Save &game, const danger::Event &event,
                   Elapsed elapsed) {
  memset(p, 0, size);
  memcpy(p, "GVO1", 4); p[4] = 1; p[5] = game.leader;
  put32(p+8, game.revision); put32(p+12, game.digest());
  put32(p+16, crc(reinterpret_cast<const uint8_t *>(&event), sizeof event));
  put32(p+20, elapsed.journey); put32(p+24, elapsed.danger); seal(p, size);
}
inline bool checkpoint(Store &store, const tribe::Save &game, const danger::Event &event,
                       uint32_t now, uint32_t started, uint32_t phaseAt) {
  if ((game.leader != 1 && game.leader != 2) || !game.valid(game.leader) || !event.valid(game)) return false;
  if (!timed(game,event)) return true;
  uint8_t record[size]; encode(record, game, event, capture(game,event,now,started,phaseAt));
  return verifiedWrite(store,key,record,sizeof record);
}
inline Restore restore(Store &store, const tribe::Save &game, const danger::Event &event,
                       Elapsed &elapsed) {
  elapsed = Elapsed{};
  if (!timed(game,event)) return Restore::Missing;
  uint8_t record[size]; size_t n = 0;
  Read r = store.read(key,record,sizeof record,n);
  // Older firmware has no checkpoint. Keep its existing phase and deadline;
  // no unrecorded elapsed time can be inferred.
  if (r == Read::Missing) return Restore::Missing;
  if (r != Read::Found || n != size || memcmp(record,"GVO1",4) || record[4] != 1 ||
      record[5] != game.leader || get16(record+6) || !sealed(record,n)) return Restore::Error;
  if (get32(record+8) != game.revision || get32(record+12) != game.digest() ||
      get32(record+16) != crc(reinterpret_cast<const uint8_t *>(&event),sizeof event))
    return Restore::Stale;
  Elapsed saved{get32(record+20),get32(record+24)};
  if (saved.journey > game.duration() || saved.danger > dangerDuration(event)) return Restore::Error;
  elapsed = saved;
  return Restore::Restored;
}
} // namespace activity_ota
