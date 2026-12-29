#include "chieftain_training.h"
#include <assert.h>
#include <map>
#include <string>
#include <vector>

using namespace chieftain;
using inner_circle::Archetype;
using Bytes = std::vector<uint8_t>;
struct Cut {};
struct Memory : Store {
  std::map<std::string, Bytes> data;
  bool fail = false, cut = false, failReadback = false, wrote = false;
  Read read(const char *k, uint8_t *p, size_t cap, size_t &n) override {
    if (failReadback && wrote && !strcmp(k, key)) return Read::Error;
    auto it = data.find(k);
    if (it == data.end()) return Read::Missing;
    n = it->second.size();
    if (n > cap) return Read::Error;
    memcpy(p, it->second.data(), n);
    return Read::Found;
  }
  bool write(const char *k, const uint8_t *p, size_t n) override {
    if (fail) return false;
    data[k] = Bytes(p, p + n); wrote = true;
    if (cut) throw Cut{};
    return true;
  }
};
Memory fixture(uint8_t seat) {
  Memory m;
  tribe::Save s; s.leader = seat;
  for (int i : {1, 3, 5, 7}) s.scouts[i] = 40;
  s.scouts[9] = 40 | tribe::lost; s.checksum = s.digest();
  auto p = reinterpret_cast<const uint8_t *>(&s);
  m.data["a"] = Bytes(p, p + sizeof s);
  assert(save_migration::run(m, seat) == save_migration::Result::Migrated);
  return m;
}
uint32_t origin(const Memory &m) {
  const auto &a = m.data.at(save_migration::destinationKey);
  return save_migration::get32(a.data() + a.size() - 4);
}
Bytes v3(const Memory &m, uint8_t seat, const State &s) {
  Bytes full(recordSize); encode(s, seat, origin(m), full.data());
  full.resize(combatRecordSize);
  memcpy(full.data(), "GVC3", 4); save_migration::put16(full.data()+4, 3);
  save_migration::seal(full.data(), full.size());
  return full;
}
int main() {
  for (uint8_t seat : {1, 2}) {
    Memory m = fixture(seat);
    State old; old.mentoring = 24; old.warCredit = 3; old.practice = 9;
    m.data[key] = v3(m, seat, old);
    auto original = m.data;
    Session s(m); assert(s.open(seat, true, 0));
    assert(m.data[key].size() == circleRecordSize && s.current().circle.pristine());
    assert(!s.eligible(1) && !s.eligible(9) && !s.eligible(-1));
    assert(s.chooseChief(Archetype::Melee, false) == Outcome::Rejected);
    assert(s.chooseChief(Archetype::Unchosen, true) == Outcome::Rejected);
    assert(s.chooseChief(Archetype::Melee, true) == Outcome::Saved);
    assert(s.chooseChief(Archetype::Magic, true) == Outcome::Rejected);
    assert(s.appoint(1, 1, Archetype::Ranged, true) == Outcome::Rejected);
    // Existing quarter credits count, but a partial practice does not.
    State threshold = s.current(); threshold.warCredit = 4;
    Bytes v4record(recordSize); encode(threshold, seat, origin(m), v4record.data());
    m.data[key] = v4record;
    assert(s.open(seat, true, 0));
    assert(s.eligible(1) && !s.eligible(9));
    assert(s.appoint(0, 1, Archetype::Ranged, true) == Outcome::Rejected);
    assert(s.appoint(4, 1, Archetype::Ranged, true) == Outcome::Rejected);
    assert(s.appoint(1, 1, Archetype::Ranged, false) == Outcome::Rejected);
    assert(s.appoint(1, 1, Archetype::Melee, true) == Outcome::Rejected);
    assert(s.appoint(1, 9, Archetype::Ranged, true) == Outcome::Rejected);
    assert(s.appoint(1, 1, Archetype::Ranged, true) == Outcome::Saved);
    assert(!s.eligible(1));
    assert(s.appoint(1, 3, Archetype::Magic, true) == Outcome::Rejected);
    assert(s.appoint(2, 1, Archetype::Stealth, true) == Outcome::Rejected);
    assert(s.appoint(2, 3, Archetype::Ranged, true) == Outcome::Rejected);
    assert(s.appoint(2, 3, Archetype::Stealth, true) == Outcome::Saved);
    assert(s.appoint(3, 5, Archetype::Magic, true) == Outcome::Saved);
    Session reboot(m); assert(reboot.open(seat, true, 0));
    assert(reboot.current().circle.followers[2] == 5);
    assert(reboot.start(60, true, 0) == Outcome::Saved);
    assert(reboot.chooseChief(Archetype::Magic, true) == Outcome::Rejected);
    for (const auto &entry : original) if (entry.first != key) assert(m.data.at(entry.first) == entry.second);
    auto good = m.data[key];
    for (unsigned offset : {68u, 69u, 72u, 73u, 75u}) {
      auto bad = good; bad[offset] = 254;
      save_migration::seal(bad.data(), bad.size()); m.data[key] = bad;
      assert(!reboot.open(seat, true, 0) && m.data[key] == bad);
    }
    auto bad = good; bad[72] = 9; save_migration::seal(bad.data(), bad.size());
    m.data[key] = bad; assert(!reboot.open(seat, true, 0));
  }
  // A committed migration retains the active timer and frozen combat.
  for (bool cut : {false, true}) {
    Memory m = fixture(1); State old;
    old.mentoring = 12; old.warCredit = 4; old.activity = Activity::Warleading;
    old.duration = 90; old.remaining = 60; old.anchor = 1000;
    old.combat = rollCombat(true, 1, 6, 0, 0, 4);
    m.data[key] = v3(m, 1, old); m.cut = cut; m.fail = !cut;
    Session s(m);
    try { assert(!s.open(1, true, 0, 1010)); assert(!cut); }
    catch (const Cut &) { assert(cut); }
    m.cut = m.fail = false;
    Session resumed(m); assert(resumed.open(1, true, 0, 1010));
    assert(resumed.current().remaining == 50 && resumed.current().combat.die == 6);
    assert(resumed.current().mentoring == 12 && resumed.current().warCredit == 4);
    assert(resumed.chooseChief(Archetype::Magic, true) == Outcome::Rejected);
  }
  // A successful write with failed verification is recovered from disk.
  Memory m = fixture(2); Session s(m); assert(s.open(2, true, 0, 0, true));
  m.wrote = false; m.failReadback = true;
  assert(s.chooseChief(Archetype::Magic, true) == Outcome::StorageError && !s.ready());
  m.failReadback = false; assert(s.open(2, true, 0));
  assert(s.current().circle.roles[0] == Archetype::Magic);
  return 0;
}
