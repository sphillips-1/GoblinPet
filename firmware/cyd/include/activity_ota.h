#pragma once
// A legacy activity's phase/target and rewards already persist in a/b and
// danger1. This separate record checkpoints elapsed phase time for OTA and
// restart recovery without changing either source save.
#include "save_migration.h"
#include "camp_danger.h"

namespace activity_ota {
using namespace save_migration;
constexpr const char *key = "ota-time1";
constexpr size_t oldSize = 32, size = 40;
constexpr uint32_t attackMs = 10000, rescueMs = danger::rescueSeconds * 1000;
enum class Restore { Missing, Stale, Restored, Error };
struct Elapsed {
  uint32_t journey, danger;
  uint64_t utc;
  Elapsed(uint32_t j=0, uint32_t d=0, uint64_t u=0) : journey(j), danger(d), utc(u) {}
};
struct Binding {
  uint32_t revision=0, roster=0, event=0;
  bool operator==(const Binding &b) const {
    return revision==b.revision && roster==b.roster && event==b.event;
  }
};
inline Binding binding(const tribe::Save &game, const danger::Event &event) {
  Binding b; b.revision=game.revision; b.roster=game.digest();
  b.event=crc(reinterpret_cast<const uint8_t *>(&event),sizeof event); return b;
}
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
  memcpy(p, "GVO1", 4); p[4] = 2; p[5] = game.leader;
  p[6] = game.phase; p[7] = event.phase;
  put32(p+8, game.revision); put32(p+12, game.digest());
  put32(p+16, crc(reinterpret_cast<const uint8_t *>(&event), sizeof event));
  put32(p+20, elapsed.journey); put32(p+24, elapsed.danger);
  put32(p+28,uint32_t(elapsed.utc)); put32(p+32,uint32_t(elapsed.utc>>32)); seal(p, size);
}
inline bool checkpoint(Store &store, const tribe::Save &game, const danger::Event &event,
                       uint32_t now, uint32_t started, uint32_t phaseAt, uint64_t utc=0) {
  if ((game.leader != 1 && game.leader != 2 && game.leader != 3) || !game.valid(game.leader) || !event.valid(game)) return false;
  if (!timed(game,event)) return true;
  Elapsed elapsed=capture(game,event,now,started,phaseAt); elapsed.utc=utc;
  uint8_t record[size]; encode(record, game, event, elapsed);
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
  if (r != Read::Found || (n != oldSize && n != size) || memcmp(record,"GVO1",4) ||
      (n == oldSize ? record[4] != 1 || get16(record+6) : record[4] != 2) ||
      record[5] != game.leader || !sealed(record,n)) return Restore::Error;
  if (get32(record+8) != game.revision || get32(record+12) != game.digest() ||
      get32(record+16) != crc(reinterpret_cast<const uint8_t *>(&event),sizeof event))
    return Restore::Stale;
  if (n == size && (record[6] != game.phase || record[7] != event.phase)) return Restore::Stale;
  Elapsed saved{get32(record+20),get32(record+24),
    n == size ? uint64_t(get32(record+28)) | uint64_t(get32(record+32))<<32 : 0};
  if (saved.journey > game.duration() || saved.danger > dangerDuration(event)) return Restore::Error;
  elapsed = saved;
  return Restore::Restored;
}
// Subtract this boot's elapsed time, which live timers already count. Clamp
// before multiplying so a far-future wall time cannot overflow.
inline void creditOffline(Elapsed &e, const tribe::Save &game, const danger::Event &event,
                          uint64_t utc, uint64_t bootElapsedSeconds) {
  if (e.journey > game.duration() || e.danger > dangerDuration(event) ||
      !e.utc || utc < e.utc || utc-e.utc < bootElapsedSeconds) return;
  uint64_t seconds=utc-e.utc-bootElapsedSeconds;
  uint32_t journeyLeft=game.duration()-e.journey, dangerLeft=dangerDuration(event)-e.danger;
  e.journey += seconds >= (uint64_t(journeyLeft)+999)/1000 ? journeyLeft : uint32_t(seconds*1000);
  e.danger += seconds >= (uint64_t(dangerLeft)+999)/1000 ? dangerLeft : uint32_t(seconds*1000);
}
} // namespace activity_ota
