#include "save_migration.h"
#include <assert.h>
#include <map>
#include <string>
#include <vector>
#include <stdio.h>

using namespace save_migration;
using Bytes = std::vector<uint8_t>;
struct PowerLoss {};
struct Memory : Store {
  std::map<std::string, Bytes> data;
  int writes = 0, cutAfter = -1, failWrite = -1;
  const char *failRead = nullptr;
  Read read(const char *key, uint8_t *out, size_t capacity, size_t &size) override {
    if (failRead && !strcmp(key, failRead)) return Read::Error;
    auto it = data.find(key);
    if (it == data.end()) return Read::Missing;
    size = it->second.size();
    if (size > capacity) return Read::Error;
    if (size) memcpy(out, it->second.data(), size);
    return Read::Found;
  }
  bool write(const char *key, const uint8_t *p, size_t n) override {
    // The engine must never write legacy, identity, provisioning or other keys.
    assert(!strcmp(key, "mig-a") || !strcmp(key, "mig-b") ||
           !strcmp(key, journalKey) || !strcmp(key, destinationKey));
    ++writes;
    if (writes == failWrite) return false;
    data[key] = Bytes(p, p + n);
    if (writes == cutAfter) throw PowerLoss{};
    return true;
  }
};
static_assert(sizeof(tribe::Save) == legacySize, "Legacy size changed");
static_assert(offsetof(tribe::Save, scouts) == 9 && offsetof(tribe::Save, gold) == 74 &&
              offsetof(tribe::Save, checksum) == 76, "Legacy offsets changed");
Bytes legacy(uint8_t seat, uint32_t revision, bool full = false) {
  tribe::Save s;
  s.leader = seat; s.revision = revision; s.format = 2; s.gold = 321;
  if (full) for (int i = 0; i < tribe::slots; ++i)
    s.scouts[i] = 40 + (i % tribe::bosses[i].classCount) | (i % 3 == 0 ? tribe::lost : 0);
  s.checksum = s.digest();
  auto p = reinterpret_cast<const uint8_t *>(&s);
  return Bytes(p, p + sizeof s);
}
void fixLegacy(Bytes &b) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 76; ++i) h = (h ^ b[i]) * 16777619u;
  put32(b.data() + 76, h);
}
Memory fixture(bool full = false) {
  Memory m;
  m.data["a"] = legacy(1, 10, full); m.data["b"] = legacy(1, 11, full);
  m.data["wifi"] = {1, 2, 3}; m.data["cyd-ota"] = {4, 5}; m.data["danger1"] = {6};
  return m;
}
int main() {
  const uint8_t check[] = {'1','2','3','4','5','6','7','8','9'};
  assert(crc(check, sizeof check) == 0xcbf43926u);
  Memory empty;
  assert(run(empty, 1) == Result::NoLegacy && !empty.writes);
  assert(run(empty, 0) == Result::Conflict);
  for (bool full : {false, true}) {
    Memory m = fixture(full); auto original = m.data;
    assert(run(m, 1) == Result::Migrated && m.writes == 5);
    auto d = m.data[destinationKey];
    assert(validEnvelope(d.data(), d.size(), 1) && !validEnvelope(d.data(), d.size(), 2));
    assert(get32(d.data() + 8) == 11 && get16(d.data() + 20) == 0);
    assert(!memcmp(d.data() + 22, original["b"].data() + 9, tribe::slots));
    for (auto &entry : original) assert(m.data[entry.first] == entry.second);
    assert(run(m, 1) == Result::AlreadyMigrated && m.writes == 5);
    assert(run(m, 1, true) == Result::RolledBack && m.writes == 6);
    assert(run(m, 1) == Result::RolledBack && m.writes == 6);
    for (auto &entry : original) assert(m.data[entry.first] == entry.second);
    // Power loss after each durable key replacement, including final commit.
    for (int cut = 1; cut <= 5; ++cut) {
      Memory reboot = fixture(full); reboot.cutAfter = cut;
      try { run(reboot, 1); assert(false); } catch (const PowerLoss &) {}
      reboot.cutAfter = -1;
      Result r = run(reboot, 1);
      assert(r == Result::Migrated || r == Result::AlreadyMigrated);
      assert(reboot.data[destinationKey] == d && run(reboot, 1) == Result::AlreadyMigrated);
    }
    for (int fail = 1; fail <= 5; ++fail) {
      Memory retry = fixture(full); retry.failWrite = fail;
      assert(run(retry, 1) == Result::IoError);
      retry.failWrite = -1;
      assert(run(retry, 1) == Result::Migrated && retry.data[destinationKey] == d);
    }
  }
  Memory one = fixture(); one.data.erase("a");
  assert(run(one, 1) == Result::Migrated && one.data["mig-a"][4] == 0);
  Memory partial = fixture(); partial.data["a"] = {1, 2, 3};
  assert(run(partial, 1) == Result::Migrated && partial.data["mig-a"][5] == 3);
  Memory corrupt = fixture(); corrupt.data["a"][76] ^= 1; corrupt.data["b"].resize(12);
  assert(run(corrupt, 1) == Result::InvalidLegacy && !corrupt.writes);
  Memory fallback = fixture(); fallback.data["b"][76] ^= 1;
  assert(run(fallback, 1) == Result::Migrated && get32(fallback.data[destinationKey].data()+8) == 10);
  Memory future = fixture(); future.data["b"][4] = 3;
  assert(run(future, 1) == Result::Unsupported && !future.writes);
  Memory wrong = fixture(); wrong.data["b"] = legacy(2, 11);
  assert(run(wrong, 1) == Result::Conflict && !wrong.writes);
  Memory tie = fixture(); tie.data["b"] = legacy(1, 10, true);
  assert(run(tie, 1) == Result::Conflict);
  Memory wrap = fixture(); wrap.data["a"] = legacy(1, UINT32_MAX); wrap.data["b"] = legacy(1, 0);
  assert(run(wrap, 1) == Result::Migrated && get32(wrap.data[destinationKey].data()+8) == 0);
  Memory ambiguous = fixture(); ambiguous.data["b"] = legacy(1, 10 + 0x80000000u);
  assert(run(ambiguous, 1) == Result::Conflict && !ambiguous.writes);
  Memory invalid = fixture(); invalid.data["b"][9] = 1; fixLegacy(invalid.data["b"]);
  assert(run(invalid, 1) == Result::Migrated && get32(invalid.data[destinationKey].data()+8) == 10);
  Memory active = fixture(); active.data["b"][7] = tribe::Journey;
  active.data["b"][8] = 0; active.data["b"][9] = tribe::lost | 40; fixLegacy(active.data["b"]);
  assert(run(active, 1) == Result::Migrated);
  auto &env = active.data[destinationKey];
  assert(validEnvelope(env.data(), env.size(), 1) && env[17] == tribe::Journey);
  env.back() ^= 1;
  assert(!validEnvelope(env.data(), env.size(), 1) && run(active, 1) == Result::Conflict);
  Memory changed = fixture(); assert(run(changed, 1) == Result::Migrated);
  changed.data["b"] = legacy(1, 12);
  assert(run(changed, 1, true) == Result::Conflict);
  Memory orphan = fixture(); orphan.data[destinationKey] = {0};
  assert(run(orphan, 1) == Result::Conflict);
  Memory badJournal = fixture(); badJournal.data[journalKey] = {0};
  assert(run(badJournal, 1) == Result::Conflict);
  Memory badRead = fixture(); badRead.failRead = "a";
  assert(run(badRead, 1) == Result::IoError && !badRead.writes);
  Memory noRollback = fixture(); assert(run(noRollback, 1, true) == Result::Conflict && !noRollback.writes);
  Memory prepared = fixture(); prepared.cutAfter = 3;
  try { run(prepared, 1); assert(false); } catch (const PowerLoss &) {}
  prepared.cutAfter = -1;
  assert(run(prepared, 1, true) == Result::RolledBack && !prepared.data.count(destinationKey));
  assert(run(prepared, 1) == Result::RolledBack);
  Memory rollbackCut = fixture(); assert(run(rollbackCut, 1) == Result::Migrated);
  rollbackCut.cutAfter = rollbackCut.writes + 1;
  try { run(rollbackCut, 1, true); assert(false); } catch (const PowerLoss &) {}
  rollbackCut.cutAfter = -1;
  assert(run(rollbackCut, 1) == Result::RolledBack);
  Memory backupDamage = fixture(); assert(run(backupDamage, 1) == Result::Migrated);
  backupDamage.data["mig-a"][7] ^= 1;
  assert(run(backupDamage, 1) == Result::Conflict);
  Memory staleBackup = fixture(); staleBackup.data["mig-a"] = {0};
  assert(run(staleBackup, 1) == Result::Conflict);
  Memory missingDest = fixture(); assert(run(missingDest, 1) == Result::Migrated);
  missingDest.data.erase(destinationKey);
  assert(run(missingDest, 1) == Result::Conflict);
  Memory oversized = fixture(); oversized.data["a"].resize(legacySize + 1);
  assert(run(oversized, 1) == Result::IoError && !oversized.writes);
  Memory readDest = fixture(); readDest.failRead = destinationKey;
  assert(run(readDest, 1) == Result::IoError);
  Memory invalidPhase = fixture(); invalidPhase.data["b"][7] = tribe::Battle;
  fixLegacy(invalidPhase.data["b"]);
  assert(run(invalidPhase, 1) == Result::Migrated && get32(invalidPhase.data[destinationKey].data()+8) == 10);
  Memory oldFormat = fixture(); oldFormat.data["b"][4] = 1;
  put16(oldFormat.data["b"].data()+74, 0); fixLegacy(oldFormat.data["b"]);
  assert(run(oldFormat, 1) == Result::Migrated);
  auto badEnvelope = oldFormat.data[destinationKey];
  badEnvelope[20] = 1; seal(badEnvelope.data(), badEnvelope.size());
  assert(!validEnvelope(badEnvelope.data(), badEnvelope.size(), 1));
  assert(!validEnvelope(badEnvelope.data(), 1, 1));
  puts("Save migration fixtures passed");
}
