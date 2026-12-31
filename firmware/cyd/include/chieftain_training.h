#pragma once
// Host-testable training/persistence core. The live activation controller
// gates access on a committed archive and safe legacy handoff.
#include "save_migration.h"
#include "chieftain_combat.h"
#include "inner_circle.h"
#include "tribal_combat.h"
#include "living_world.h"
#include "patrol_policy.h"
#include "living_encounters.h"
#include "living_defense.h"
#include "warband_recruitment.h"
#ifdef KING_GAME_146
#include "rescue_recruitment.h"
#endif
#include "rival_coop.h"

namespace chieftain {
using save_migration::Store;
using save_migration::Read;
constexpr const char *key = "chief1";
constexpr size_t legacyRecordSize = 40, mentoringRecordSize = 48, combatRecordSize = 72, recordSize = 80;
constexpr uint16_t version = 4;

enum class Activity : uint8_t { Idle, Training, Mentoring, Duel, Warleading, DuelRecovery, WarRecovery };
enum class Outcome { Rejected, Unchanged, Saved, Completed, StorageError };
struct State {
  uint64_t practice = 0; // Earned since migration, not inferred legacy levels.
  // The immutable archive is the cohort: every present follower participates.
  // Each earns this same count; absent/missing slots never receive credit.
  uint64_t mentoring = 0;
  uint64_t duelCredit = 0, warCredit = 0;
  Combat combat{};
  CombatResult lastResult = CombatResult::None;
  inner_circle::Roster circle{};
  uint64_t leaderPractice() const {
    return sumPractice(sumPractice(practice, mentoring), combatPractice(duelCredit, warCredit));
  }
  uint64_t cohortPractice() const { return sumPractice(mentoring, warCredit / 4); }
  bool pristine() const {
    return !busy() && circle.pristine() && !practice && !mentoring && !duelCredit && !warCredit &&
      lastResult == CombatResult::None;
  }
  bool busy() const { return activity != Activity::Idle; }
  bool mentoringBusy() const { return activity == Activity::Mentoring; }
  bool battling() const { return activity == Activity::Duel || activity == Activity::Warleading; }
  bool recovering() const { return activity == Activity::DuelRecovery || activity == Activity::WarRecovery; }
  bool groupBusy() const {
    return mentoringBusy() || activity == Activity::Warleading || activity == Activity::WarRecovery;
  }
  bool combatBusy() const { return battling() || recovering(); }
  uint64_t anchor = 0;   // Trusted UTC seconds at the last durable checkpoint, or 0.
  uint32_t duration = 0, remaining = 0;
  Activity activity = Activity::Idle;
  unsigned progress() const {
    return busy() && duration
      ? unsigned(uint64_t(duration - remaining) * 100 / duration) : 0;
  }
};
inline uint64_t get64(const uint8_t *p) {
  return uint64_t(save_migration::get32(p)) | uint64_t(save_migration::get32(p + 4)) << 32;
}
inline void put64(uint8_t *p, uint64_t v) {
  save_migration::put32(p, uint32_t(v));
  save_migration::put32(p + 4, uint32_t(v >> 32));
}
inline void encode(const State &s, uint8_t seat, uint32_t origin, uint8_t *p) {
  using namespace save_migration;
  memcpy(p, "GVC4", 4); put16(p + 4, version); p[6] = seat; p[7] = uint8_t(s.activity);
  put32(p + 8, origin); put64(p + 12, s.practice);
  put32(p + 20, s.duration); put32(p + 24, s.remaining); put64(p + 28, s.anchor);
  put64(p + 36, s.mentoring);
  put64(p + 44, s.duelCredit); put64(p + 52, s.warCredit);
  put16(p + 60, s.combat.player); put16(p + 62, s.combat.enemy);
  p[64] = s.combat.skulls; p[65] = s.combat.die; p[66] = uint8_t(s.lastResult); p[67] = 0;
  for (unsigned i = 0; i < 4; ++i) p[68 + i] = uint8_t(s.circle.roles[i]);
  for (unsigned i = 0; i < 3; ++i) p[72 + i] = s.circle.followers[i];
  p[75] = 0;
  seal(p, recordSize);
}
inline bool decode(const uint8_t *p, size_t n, uint8_t seat, uint32_t origin, State &s) {
  using namespace save_migration;
  const bool old = n == legacyRecordSize && !memcmp(p, "GVC1", 4) && get16(p + 4) == 1;
  const bool v2 = n == mentoringRecordSize && !memcmp(p, "GVC2", 4) && get16(p + 4) == 2;
  const bool v3 = n == combatRecordSize && !memcmp(p, "GVC3", 4) && get16(p + 4) == 3;
  const bool current = n == recordSize && !memcmp(p, "GVC4", 4) && get16(p + 4) == version;
  if ((!old && !v2 && !v3 && !current) || p[6] != seat ||
      p[7] > uint8_t(old ? Activity::Training : v2 ? Activity::Mentoring : Activity::WarRecovery) ||
      get32(p + 8) != origin || !sealed(p, n)) return false;
  State next;
  next.activity = Activity(p[7]); next.practice = get64(p + 12);
  if (v2 || v3 || current) next.mentoring = get64(p + 36);
  if (v3 || current) {
    next.duelCredit = get64(p + 44); next.warCredit = get64(p + 52);
    next.combat = {get16(p + 60), get16(p + 62), p[64], p[65]};
    if (p[66] > uint8_t(CombatResult::WarLost) || p[67]) return false;
    next.lastResult = CombatResult(p[66]);
  }
  if (current) {
    for (unsigned i = 0; i < 4; ++i) next.circle.roles[i] = inner_circle::Archetype(p[68 + i]);
    for (unsigned i = 0; i < 3; ++i) next.circle.followers[i] = p[72 + i];
    if (p[75] || !next.circle.valid()) return false;
  }
  next.duration = get32(p + 20); next.remaining = get32(p + 24); next.anchor = get64(p + 28);
  if (next.activity == Activity::Idle ? (next.duration || next.remaining || next.anchor)
      : (!next.duration || !next.remaining || next.remaining > next.duration)) return false;
  if (next.combatBusy()) {
    if (!next.combat.valid()) return false;
    if (next.battling() && next.lastResult != CombatResult::None) return false;
    if (next.recovering() && (next.combat.won() || next.lastResult !=
        (next.groupBusy() ? CombatResult::WarLost : CombatResult::DuelLost))) return false;
  } else if (!next.combat.empty()) return false;
  if ((next.lastResult == CombatResult::DuelWon || next.lastResult == CombatResult::DuelLost)
      && !next.duelCredit) return false;
  if ((next.lastResult == CombatResult::WarWon || next.lastResult == CombatResult::WarLost)
      && !next.warCredit) return false;
  s = next;
  return true;
}
inline void idle(State &s) {
  s.activity = Activity::Idle;
  s.duration = s.remaining = 0;
  s.anchor = 0;
  s.combat = Combat{};
}
inline bool advance(State &s, uint64_t elapsed) {
  if (!s.busy()) return false;
  if (elapsed < s.remaining) {
    s.remaining -= uint32_t(elapsed);
    return false;
  }
  elapsed -= s.remaining;
  if (s.battling()) {
    const bool group = s.groupBusy(), won = s.combat.won();
    uint64_t &credit = group ? s.warCredit : s.duelCredit;
    credit = sumPractice(credit, combatReward(s.combat));
    s.lastResult = group ? (won ? CombatResult::WarWon : CombatResult::WarLost)
                         : (won ? CombatResult::DuelWon : CombatResult::DuelLost);
    if (!won) {
      s.activity = group ? Activity::WarRecovery : Activity::DuelRecovery;
      s.duration = s.remaining = recoverySeconds(group);
      // The same elapsed interval may cover both fight and recovery. No
      // further reward after this phase; no additional fight can auto-start.
      if (elapsed < s.remaining) {
        s.remaining -= uint32_t(elapsed);
        return true;
      }
    }
  } else if (!s.recovering()) {
    uint64_t &earned = s.mentoringBusy() ? s.mentoring : s.practice;
    if (earned != UINT64_MAX) ++earned;
  }
  idle(s);
  return true;
}

// Reuse the approved migration verifier, but make every write impossible.
// Only AlreadyMigrated (committed journal, original banks, backups and
// destination all matching) allows this milestone to initialize.
class ReadOnly final : public Store {
  Store &source;
public:
  explicit ReadOnly(Store &s) : source(s) {}
  Read read(const char *k, uint8_t *p, size_t cap, size_t &n) override {
    return source.read(k, p, cap, n);
  }
  bool write(const char *, const uint8_t *, size_t) override { return false; }
};

// GVC5 keeps the complete roster, timers and rewards in one atomic NVS key.
// The GVC4 prefix is retained for lossless migration of the chief's activity.
constexpr size_t circleMemberSize = 14, circleWorkSize = 18, circleMaskSize = (tribe::slots + 7) / 8;
constexpr size_t circleMembersAt = 76;
constexpr size_t circleWorkAt = circleMembersAt + tribe::slots * circleMemberSize;
constexpr size_t circleMasksAt = circleWorkAt + 3 * circleWorkSize;
constexpr size_t circleFlagsAt = circleMasksAt + 4 * circleMaskSize;
constexpr size_t circleV5RecordSize = circleFlagsAt + 1 + 4;
constexpr size_t circleCombatAt = circleFlagsAt + 1, circleCombatSize = 9;
constexpr size_t circleV6RecordSize = circleCombatAt + 3 * circleCombatSize + 4;
constexpr size_t tribalAt = circleV6RecordSize - 4, tribalBytes = 20;
constexpr size_t circleV7RecordSize = circleV6RecordSize + tribalBytes;
constexpr size_t recruitAt = circleV7RecordSize - 4;
constexpr size_t circleV8RecordSize = circleV7RecordSize + 3 * circleMemberSize;
constexpr size_t livingWorldAt = circleV8RecordSize - 4, livingWorldBytes = 36;
constexpr size_t circleV9RecordSize = circleV8RecordSize + livingWorldBytes;
constexpr size_t livingEventsAt = circleV9RecordSize - 4, livingEventsBytes = 72;
constexpr size_t circleV10RecordSize = circleV9RecordSize + livingEventsBytes;
constexpr size_t rivalRallyAt = circleV10RecordSize - 4, rivalRallyBytes = 16;
constexpr size_t rivalCoopAt = rivalRallyAt + rivalRallyBytes;
constexpr size_t circleV11RecordSize = circleV10RecordSize + rivalRallyBytes + rival_coop::saveSize;
constexpr size_t levelingAt = circleV11RecordSize - 4;
constexpr size_t circleV12RecordSize = circleV11RecordSize + circleMaskSize + 1;
#ifdef KING_GAME_146
constexpr size_t rescueAt=circleV12RecordSize-4;
constexpr size_t circleRecordSize=circleV12RecordSize+circleMaskSize+4;
#else
constexpr size_t circleRecordSize=circleV12RecordSize;
#endif
constexpr unsigned roleSessions = 5;

struct Member {
  uint64_t whole = 0;
  uint8_t quarter = 0;
  inner_circle::Archetype role = inner_circle::Archetype::Unchosen;
  uint8_t matching[4] = {};
  void credit(uint64_t quarters) {
    uint64_t add = quarters / 4;
    unsigned rem = quarter + unsigned(quarters % 4);
    whole = sumPractice(whole, sumPractice(add, rem / 4));
    quarter = whole == UINT64_MAX ? 0 : rem % 4;
  }
};
struct Work {
  uint64_t anchor = 0;
  uint32_t duration = 0, remaining = 0;
  Activity activity = Activity::Idle;
  Combat combat{};
  CombatResult lastResult=CombatResult::None;
  bool busy() const { return activity != Activity::Idle; }
  void idle() {
    anchor=0; duration=remaining=0; activity=Activity::Idle; combat=Combat{};
  }
  bool valid() const {
    if (uint8_t(lastResult)>uint8_t(CombatResult::WarLost)) return false;
    if (activity==Activity::Idle) return !(anchor || duration || remaining) && combat.empty();
    if (activity>Activity::WarRecovery || !duration || !remaining || remaining>duration) return false;
    if (activity==Activity::Duel || activity==Activity::Warleading)
      return combat.valid() && combat.enemy==fixedEnemy(activity==Activity::Warleading,combat.skulls) &&
        lastResult==CombatResult::None;
    if (activity==Activity::DuelRecovery || activity==Activity::WarRecovery)
      return combat.valid() && combat.enemy==fixedEnemy(activity==Activity::WarRecovery,combat.skulls) &&
        !combat.won() && lastResult==
        (activity==Activity::WarRecovery ? CombatResult::WarLost : CombatResult::DuelLost);
    return (activity==Activity::Training || activity==Activity::Mentoring) && combat.empty() &&
      lastResult==CombatResult::None;
  }
};
struct CircleState {
  State chief;
  uint8_t presentSlots[circleMaskSize] = {};
  bool leveled = false;
#ifdef KING_GAME_146
  rescue_recruitment::State rescue{};
#endif
  Member members[tribe::slots];
  Member recruits[3];
  Work work[3];
  uint8_t masks[4][circleMaskSize] = {};
  bool legacyGroup = false;
  tribal_combat::State tribal{};
  uint64_t tribalAnchor = 0;
  living_world::State world{};
  living_encounters::State encounters{};
  living_defense::State defense{};
  living_legendary::Records legends{};
  uint32_t interceptions=0, defenses=0, tribalWins=0;
  uint16_t sceneRemaining=0;
  uint16_t worldRecovery[4]{};
  uint64_t rivalRally = 0, lastRivalRelease = 0;
  rival_coop::State coop{};
  bool tribalBusy() const { return tribal.phase != tribal_combat::Phase::Idle; }
  bool has(unsigned leader, int slot) const {
    return leader < 4 && slot >= 0 && slot < tribe::slots &&
      (masks[leader][slot/8] & (1u << (slot%8)));
  }
  void mark(unsigned leader, int slot) { masks[leader][slot/8] |= uint8_t(1u << (slot%8)); }
  void clear(unsigned leader) { memset(masks[leader], 0, circleMaskSize); }
  bool busy(unsigned leader) const {
    return leader == 0 ? chief.busy() : leader < 4 && work[leader-1].busy();
  }
  bool pristine() const {
    if (!chief.pristine() || rivalRally || lastRivalRelease || coop.counter ||
        coop.phase!=rival_coop::Phase::Idle) return false;
    for (const auto &m : members) {
      if (m.whole || m.quarter || m.role != inner_circle::Archetype::Unchosen) return false;
      for (auto n : m.matching) if (n) return false;
    }
    for (auto &w : work) if (w.busy()) return false;
    return !legacyGroup && tribal.result==tribal_combat::Result::None && !tribalBusy() &&
      living_world::pristine(world) && !encounters.serial && !interceptions &&
      !defenses && !tribalWins && !legends.unlocked && !living_legendary::trophies(legends);
  }
};

inline Member &memberAt(CircleState &s,int slot) {
  return slot >= tribe::slots ? s.recruits[slot-tribe::slots] : s.members[slot];
}
inline const Member &memberAt(const CircleState &s,int slot) {
  return slot >= tribe::slots ? s.recruits[slot-tribe::slots] : s.members[slot];
}

inline void encodeCircle(const CircleState &s, uint8_t seat, uint32_t origin, uint8_t *out) {
  using namespace save_migration;
  uint8_t prefix[recordSize]; encode(s.chief, seat, origin, prefix);
  memcpy(out, prefix, circleMembersAt);
#ifdef KING_GAME_146
  memcpy(out,"GVCR",4); put16(out+4,13);
#else
  memcpy(out, "GVCZ", 4); put16(out+4, 12);
#endif
  for (int i=0;i<tribe::slots;++i) {
    uint8_t *p=out+circleMembersAt+i*circleMemberSize;
    const auto &m=s.members[i];
    put64(p,m.whole); p[8]=m.quarter; p[9]=uint8_t(m.role);
    for (unsigned r=0;r<4;++r) p[10+r]=m.matching[r];
  }
  for (unsigned i=0;i<3;++i) {
    uint8_t *p=out+circleWorkAt+i*circleWorkSize;
    const auto &w=s.work[i];
    put64(p,w.anchor); put32(p+8,w.duration); put32(p+12,w.remaining);
    p[16]=uint8_t(w.activity); p[17]=0;
  }
  memcpy(out+circleMasksAt,s.masks,sizeof s.masks);
  out[circleFlagsAt]=s.legacyGroup ? 1 : 0;
  for (unsigned i=0;i<3;++i) {
    uint8_t *p=out+circleCombatAt+i*circleCombatSize;
    const auto &w=s.work[i];
    put16(p,w.combat.player); put16(p+2,w.combat.enemy);
    p[4]=w.combat.skulls; p[5]=w.combat.die; p[6]=uint8_t(w.lastResult);
    p[7]=p[8]=0;
  }
  uint8_t *t=out+tribalAt;
  t[0]=uint8_t(s.tribal.phase); t[1]=uint8_t(s.tribal.result);
  put32(t+2,s.tribal.fight.power); put16(t+6,s.tribal.fight.enemy);
  t[8]=s.tribal.fight.skulls; t[9]=s.tribal.fight.die;
  // The maximum tribal duration is 360 seconds. Keep the timer in its
  // reserved two bytes so it cannot overlap the following UTC anchor.
  put16(t+10,uint16_t(s.tribal.remaining)); put64(t+12,s.tribalAnchor);
  for (unsigned i=0;i<3;++i) {
    uint8_t *p=out+recruitAt+i*circleMemberSize;
    const auto &m=s.recruits[i];
    put64(p,m.whole); p[8]=m.quarter; p[9]=uint8_t(m.role);
    for (unsigned r=0;r<4;++r) p[10+r]=m.matching[r];
  }
  uint8_t *world=out+livingWorldAt;
  world[0]=s.world.leader; world[1]=s.world.readiness; world[2]=s.world.remainder; world[3]=0;
  for (unsigned l=0;l<4;++l) put64(world+4+8*l,s.world.patrolSeconds[l]);
  uint8_t *e=out+livingEventsAt;
  put32(e,s.encounters.random); put32(e+4,s.encounters.delay);
  put32(e+8,s.encounters.serial); put16(e+12,uint16_t(s.encounters.id));
  e[14]=uint8_t(s.encounters.phase); e[15]=s.encounters.recipients;
  const auto &d=s.defense;
  e[16]=uint8_t(d.phase); put16(e+17,uint16_t(d.enemy)); put16(e+19,d.enemyPower);
  for (unsigned l=0;l<4;++l) put16(e+21+2*l,d.power[l]);
  e[29]=d.patrol; e[30]=d.readiness; e[31]=d.die; e[32]=d.participants; e[33]=d.fallen;
  put16(e+34,s.sceneRemaining);
  for (unsigned i=0;i<living_legendary::legendCount;++i) put32(e+36+4*i,s.legends.wins[i]);
  e[48]=s.legends.unlocked;
  put32(e+49,s.interceptions); put32(e+53,s.defenses); put32(e+57,s.tribalWins);
  e[61]=e[62]=e[63]=0;
  for (unsigned l=0;l<4;++l) put16(e+64+2*l,s.worldRecovery[l]);
  put64(out+rivalRallyAt,s.rivalRally);
  put64(out+rivalRallyAt+8,s.lastRivalRelease);
  rival_coop::encode(s.coop,out+rivalCoopAt,rival_coop::saveSize);
  memcpy(out+levelingAt,s.presentSlots,circleMaskSize);
  out[levelingAt+circleMaskSize]=s.leveled;
#ifdef KING_GAME_146
  out[rescueAt]=uint8_t(s.rescue.phase); out[rescueAt+1]=s.rescue.target;
  save_migration::put16(out+rescueAt+2,s.rescue.remaining);
  memcpy(out+rescueAt+4,s.rescue.rescued,circleMaskSize);
#endif
  seal(out,circleRecordSize);
}

// Decode the extended record without allocating a second large state on the
// stack. The caller supplies its persistent scratch state and validates slots
// against the immutable archive before publishing it.
inline bool decodeCircle(const uint8_t *p, size_t n, uint8_t seat, uint32_t origin, CircleState &s) {
  using namespace save_migration;
  const bool v5=n==circleV5RecordSize && !memcmp(p,"GVC5",4) && get16(p+4)==5;
  const bool v6=n==circleV6RecordSize && !memcmp(p,"GVC6",4) && get16(p+4)==6;
  const bool v7=n==circleV7RecordSize && !memcmp(p,"GVC7",4) && get16(p+4)==7;
  const bool v8=n==circleV8RecordSize && !memcmp(p,"GVC8",4) && get16(p+4)==8;
  const bool v9=n==circleV9RecordSize && !memcmp(p,"GVC9",4) && get16(p+4)==9;
  const bool v10=n==circleV10RecordSize && !memcmp(p,"GVCX",4) && get16(p+4)==10;
  const bool v11=n==circleV11RecordSize && !memcmp(p,"GVCY",4) && get16(p+4)==11;
  const bool old12=n==circleV12RecordSize && !memcmp(p,"GVCZ",4) && get16(p+4)==12;
#ifdef KING_GAME_146
  const bool v13=n==circleRecordSize && !memcmp(p,"GVCR",4) && get16(p+4)==13;
#else
  constexpr bool v13=false;
#endif
  const bool v12=old12 || v13;
  if ((!v5 && !v6 && !v7 && !v8 && !v9 && !v10 && !v11 && !v12 && !v13) ||
      !sealed(p,n) || p[circleFlagsAt]>1) return false;
  uint8_t prefix[recordSize];
  memcpy(prefix,p,circleMembersAt); memcpy(prefix,"GVC4",4); put16(prefix+4,4);
  seal(prefix,recordSize);
  if (!decode(prefix,recordSize,seat,origin,s.chief)) return false;
  for (int i=0;i<tribe::slots;++i) {
    const uint8_t *q=p+circleMembersAt+i*circleMemberSize; auto &m=s.members[i];
    m.whole=get64(q); m.quarter=q[8]; m.role=inner_circle::Archetype(q[9]);
    if (m.quarter>3 || (m.whole==UINT64_MAX && m.quarter) ||
        (m.role!=inner_circle::Archetype::Unchosen && !inner_circle::validArchetype(m.role))) return false;
    for (unsigned r=0;r<4;++r) {
      m.matching[r]=q[10+r]; if (m.matching[r]>roleSessions) return false;
    }
  }
  for (unsigned i=0;i<3;++i) {
    const uint8_t *q=p+circleWorkAt+i*circleWorkSize; auto &w=s.work[i];
    w.anchor=get64(q); w.duration=get32(q+8); w.remaining=get32(q+12); w.activity=Activity(q[16]);
    w.combat=Combat{}; w.lastResult=CombatResult::None;
    if (v6 || v7 || v8 || v9 || v10 || v11 || v12) {
      const uint8_t *c=p+circleCombatAt+i*circleCombatSize;
      w.combat={get16(c),get16(c+2),c[4],c[5]}; w.lastResult=CombatResult(c[6]);
      if (c[7] || c[8]) return false;
    } else if (w.activity!=Activity::Idle && w.activity!=Activity::Training &&
               w.activity!=Activity::Mentoring) return false;
    if (q[17] || !w.valid()) return false;
  }
  memcpy(s.masks,p+circleMasksAt,sizeof s.masks); s.legacyGroup=p[circleFlagsAt]!=0;
  s.tribal=tribal_combat::State{}; s.tribalAnchor=0;
  if (v7 || v8 || v9 || v10 || v11 || v12) {
    const uint8_t *t=p+tribalAt;
    s.tribal.phase=tribal_combat::Phase(t[0]); s.tribal.result=tribal_combat::Result(t[1]);
    s.tribal.fight={get32(t+2),get16(t+6),t[8],t[9]};
    s.tribal.remaining=get16(t+10); s.tribalAnchor=get64(t+12);
    if (!tribal_combat::valid(s.tribal) || (!s.tribalBusy() && s.tribalAnchor)) return false;
  }
  for (unsigned i=0;i<3;++i) {
    auto &m=s.recruits[i]; m=Member{};
    if (!v8 && !v9 && !v10 && !v11 && !v12) continue;
    const uint8_t *q=p+recruitAt+i*circleMemberSize;
    m.whole=get64(q); m.quarter=q[8]; m.role=inner_circle::Archetype(q[9]);
    if (m.quarter>3 || (m.whole==UINT64_MAX && m.quarter) ||
        (m.role!=inner_circle::Archetype::Unchosen && !inner_circle::validArchetype(m.role))) return false;
    for (unsigned r=0;r<4;++r) {
      m.matching[r]=q[10+r]; if (m.matching[r]>roleSessions) return false;
    }
  }
  s.world=living_world::State{};
  if (v9 || v10 || v11 || v12) {
    const uint8_t *world=p+livingWorldAt;
    s.world.leader=world[0]; s.world.readiness=world[1]; s.world.remainder=world[2];
    if (world[3]) return false;
    for (unsigned l=0;l<4;++l) s.world.patrolSeconds[l]=get64(world+4+8*l);
    if (!living_world::valid(s.world)) return false;
  }
  s.encounters=living_encounters::initialize(origin ^ (uint32_t(seat)*0x9e3779b9u));
  s.defense=living_defense::State{}; s.legends=living_legendary::Records{};
  s.interceptions=s.defenses=s.tribalWins=0; s.sceneRemaining=0;
  for (auto &r:s.worldRecovery) r=0;
  if (v10 || v11 || v12) {
    const uint8_t *e=p+livingEventsAt;
    s.encounters.random=get32(e); s.encounters.delay=get32(e+4);
    s.encounters.serial=get32(e+8); s.encounters.id=living_encounters::Id(get16(e+12));
    s.encounters.phase=living_encounters::Phase(e[14]); s.encounters.recipients=e[15];
    auto &d=s.defense;
    d.phase=living_defense::Phase(e[16]); d.enemy=living_legendary::EnemyId(get16(e+17));
    d.enemyPower=get16(e+19);
    for (unsigned l=0;l<4;++l) d.power[l]=get16(e+21+2*l);
    d.patrol=e[29]; d.readiness=e[30]; d.die=e[31]; d.participants=e[32]; d.fallen=e[33];
    s.sceneRemaining=get16(e+34);
    for (unsigned i=0;i<living_legendary::legendCount;++i) s.legends.wins[i]=get32(e+36+4*i);
    s.legends.unlocked=e[48]; s.interceptions=get32(e+49);
    s.defenses=get32(e+53); s.tribalWins=get32(e+57);
    for (unsigned l=0;l<4;++l) s.worldRecovery[l]=get16(e+64+2*l);
    if (e[61] || e[62] || e[63] || !living_encounters::valid(s.encounters) ||
        !living_defense::valid(d) || !living_legendary::valid(s.legends)) return false;
    const bool hostile=s.encounters.phase==living_encounters::Phase::Hostile;
    const bool welcome=s.encounters.phase==living_encounters::Phase::Welcome;
    if (hostile != (d.phase==living_defense::Phase::Intercept || d.phase==living_defense::Phase::Camp) ||
        ((hostile || welcome) != bool(s.sceneRemaining)) ||
        (!hostile && d.phase!=living_defense::Phase::Idle)) return false;
  }
  s.rivalRally=s.lastRivalRelease=0; s.coop=rival_coop::State{};
  if (v11 || v12) {
    s.rivalRally=get64(p+rivalRallyAt); s.lastRivalRelease=get64(p+rivalRallyAt+8);
    if (s.rivalRally && s.rivalRally==s.lastRivalRelease) return false;
    if (!rival_coop::decode(p+rivalCoopAt,rival_coop::saveSize,s.coop)) return false;
  }
  memset(s.presentSlots,0,sizeof s.presentSlots); s.leveled=false;
  if (v12) {
    memcpy(s.presentSlots,p+levelingAt,circleMaskSize);
    if (p[levelingAt+circleMaskSize]>1) return false;
    s.leveled=p[levelingAt+circleMaskSize]!=0;
  }
#ifdef KING_GAME_146
  s.rescue=rescue_recruitment::State{};
  if (v13) {
    s.rescue.phase=rescue_recruitment::Phase(p[rescueAt]);
    s.rescue.target=p[rescueAt+1]; s.rescue.remaining=get16(p+rescueAt+2);
    memcpy(s.rescue.rescued,p+rescueAt+4,circleMaskSize);
    if (!rescue_recruitment::valid(s.rescue)) return false;
  }
#endif
  return true;
}

// Single game-loop writer. All concurrent activities and their reward
// transitions are committed together, including when several timers expire.
// Scratch states and readback buffers are members to keep the ESP loop stack
// bounded. No separate reward claim can be replayed after a reset.
class Session {
  Store &storage;
  CircleState state{}, next{};
  uint8_t encoded[circleRecordSize]{}, check[circleRecordSize]{};
  uint64_t observed=0, bootMono=0, pendingAnchor[5]={};
  uint8_t seat=0;
  uint32_t origin=0;
  bool ready_=false, followers[tribe::slots]={};
  unsigned followerCount_=0;

  bool present(int slot) const { return slot>=0 && slot<tribe::slots && followers[slot]; }
  int appointed(const CircleState &s,int slot) const {
    for (unsigned i=1;i<4;++i) if (s.chief.circle.followers[i-1]==slot) return int(i);
    return -1;
  }
  int ownerIn(const CircleState &s,int slot) const {
    if (!present(slot) || appointed(s,slot)>=0) return -1;
    unsigned leaders[4]={0}, count=1, ordinal=0;
    for (unsigned i=1;i<4;++i)
      if (s.chief.circle.followers[i-1]!=inner_circle::vacant) leaders[count++]=i;
    for (int i=0;i<slot;++i) if (present(i) && appointed(s,i)<0) ++ordinal;
    return int(leaders[ordinal%count]);
  }
  bool leaderExists(unsigned l) const {
    return l<4 && (l==0 || state.chief.circle.followers[l-1]!=inner_circle::vacant);
  }
  uint64_t leaderPracticeIn(const CircleState &s,unsigned l) const {
    if (l>=4) return 0;
    if (!l) return s.chief.leaderPractice();
    uint8_t slot=s.chief.circle.followers[l-1];
    return slot==inner_circle::vacant ? 0 : memberAt(s,slot).whole;
  }
  uint64_t groupPracticeIn(const CircleState &s,unsigned l) const {
    unsigned n=0;
    for (int i=0;i<tribe::slots;++i) n+=ownerIn(s,i)==int(l);
    if (!n) return 0;
    uint64_t whole=0, remainder=0;
    for (int i=0;i<tribe::slots;++i) if (ownerIn(s,i)==int(l)) {
      whole+=s.members[i].whole/n;
      remainder+=s.members[i].whole%n;
    }
    return sumPractice(whole,remainder/n);
  }
  Activity activity(const CircleState &s,unsigned l) const {
    return l==0 ? s.chief.activity : l<4 ? s.work[l-1].activity : Activity::Idle;
  }
  uint32_t remaining(const CircleState &s,unsigned l) const {
    return l==0 ? s.chief.remaining : l<4 ? s.work[l-1].remaining : 0;
  }
  uint64_t anchor(const CircleState &s,unsigned l) const {
    return l==0 ? s.chief.anchor : l<4 ? s.work[l-1].anchor : 0;
  }
  static uint64_t anchorFor(uint64_t previous,uint64_t now) {
    return now && now>=previous ? now : 0;
  }
  Outcome persist(uint64_t mono,bool completed=false,bool force=false,bool releaseRally=false) {
    if (state.rivalRally && !releaseRally) return Outcome::Rejected;
    encodeCircle(next,seat,origin,encoded);
    bool changed=force;
    if (!changed) {
      encodeCircle(state,seat,origin,check);
      changed=memcmp(encoded,check,circleRecordSize)!=0;
    }
    if (changed) {
      size_t n=0;
      if (!storage.write(key,encoded,circleRecordSize) ||
          storage.read(key,check,sizeof check,n)!=Read::Found || n!=circleRecordSize ||
          memcmp(encoded,check,n)) {
        ready_=false; return Outcome::StorageError;
      }
    }
    state=next; observed=mono;
    return completed ? Outcome::Completed : changed ? Outcome::Saved : Outcome::Unchanged;
  }
  bool rallyEligible(const CircleState &s) const {
#ifdef KING_GAME_146
    if (s.rescue.active()) return false;
#endif
    if (s.tribalBusy() || s.encounters.phase!=living_encounters::Phase::Idle) return false;
    for (unsigned l=0;l<4;++l) {
      if (!inner_circle::validArchetype(s.chief.circle.roles[l]) ||
          (l && s.chief.circle.followers[l-1]==inner_circle::vacant) || s.worldRecovery[l])
        return false;
      const auto a=activity(s,l);
      if (a!=Activity::Idle && a!=Activity::Training && a!=Activity::Mentoring) return false;
    }
    return true;
  }
  bool validateMembers(const CircleState &s) const {
#ifdef KING_GAME_146
    if (!rescue_recruitment::valid(s.rescue)) return false;
    if (s.rescue.active() && (s.tribalBusy() || s.rivalRally ||
        s.world.leader!=living_world::noPatrol ||
        s.encounters.phase!=living_encounters::Phase::Idle)) return false;
    if (s.rescue.active()) for (unsigned l=0;l<4;++l)
      if (s.busy(l) || s.worldRecovery[l]) return false;
#endif
    if (!rival_coop::valid(s.coop) ||
        (s.coop.phase!=rival_coop::Phase::Idle && !s.rivalRally)) return false;
    if (s.rivalRally) {
      if (!rallyEligible(s)) return false;
      for (unsigned l=0;l<4;++l) if (anchor(s,l)) return false;
    }
    if (!living_world::valid(s.world)) return false;
    if (!living_encounters::valid(s.encounters) || !living_defense::valid(s.defense) ||
        !living_legendary::valid(s.legends)) return false;
    using EP=living_encounters::Phase;
    using DP=living_defense::Phase;
    const bool hostile=s.encounters.phase==EP::Hostile, welcome=s.encounters.phase==EP::Welcome;
    if ((hostile || welcome)!=bool(s.sceneRemaining) ||
        (welcome && s.sceneRemaining>8) ||
        (hostile && (s.defense.enemy!=living_encounters::enemyId(s.encounters.id) ||
         (s.defense.phase!=DP::Intercept && s.defense.phase!=DP::Camp) ||
         s.sceneRemaining>(s.defense.phase==DP::Intercept ? 20 : 30) ||
         (s.defense.patrol<4 && s.defense.patrol!=s.world.leader))) ||
        (!hostile && s.defense.phase!=DP::Idle)) return false;
    for (unsigned l=0;l<4;++l) {
      const uint8_t bit=uint8_t(1u<<l);
      if (s.worldRecovery[l]>120 || (s.worldRecovery[l] &&
          (s.busy(l) || !(presentMask(s)&bit)))) return false;
      if (((s.encounters.recipients | s.defense.participants) & bit) &&
          ((l && s.chief.circle.followers[l-1]==inner_circle::vacant) ||
           s.chief.circle.roles[l]==inner_circle::Archetype::Unchosen)) return false;
    }
    if (s.world.leader!=living_world::noPatrol) {
      unsigned l=s.world.leader;
      if ((l && s.chief.circle.followers[l-1]==inner_circle::vacant) ||
          s.chief.circle.roles[l]==inner_circle::Archetype::Unchosen || s.busy(l)) return false;
    }
    if (!tribal_combat::valid(s.tribal) || (!s.tribalBusy() && s.tribalAnchor)) return false;
    if (s.tribalBusy()) {
      if (s.chief.circle.followers[0]==inner_circle::vacant ||
          s.chief.circle.followers[1]==inner_circle::vacant ||
          s.chief.circle.followers[2]==inner_circle::vacant) return false;
      for (unsigned l=0;l<4;++l)
        if (s.busy(l) || !inner_circle::validArchetype(s.chief.circle.roles[l])) return false;
    }
    for (unsigned l=1;l<4;++l) {
      auto slot=s.chief.circle.followers[l-1];
      const auto &m=s.recruits[l-1];
      if (slot==inner_circle::recruitId(l)) {
        if (m.whole<inner_circle::appointmentPractice || m.role!=s.chief.circle.roles[l]) return false;
      } else {
        if (m.whole || m.quarter || m.role!=inner_circle::Archetype::Unchosen) return false;
        for (auto n:m.matching) if (n) return false;
        if (slot!=inner_circle::vacant &&
            (!present(slot) || s.members[slot].whole<inner_circle::appointmentPractice)) return false;
      }
    }
    for (int i=0;i<tribe::slots;++i) {
      const auto &m=s.members[i];
      if (!present(i)) {
        if (m.whole || m.quarter || m.role!=inner_circle::Archetype::Unchosen) return false;
        for (auto n:m.matching) if (n) return false;
      } else {
        int leader=appointed(s,i);
        if (leader>=0 && m.role!=s.chief.circle.roles[leader]) return false;
        if (leader<0 && m.role!=inner_circle::Archetype::Unchosen &&
            m.matching[unsigned(m.role)-1]<roleSessions) return false;
      }
    }
    for (unsigned l=0;l<4;++l) {
      bool busy=activity(s,l)!=Activity::Idle;
      if (l && (busy || s.work[l-1].lastResult!=CombatResult::None) &&
          s.chief.circle.followers[l-1]==inner_circle::vacant) return false;
      // The original chief may still practice and fight without a role.
      // Mentoring in that state earns general credit and no matching-role credit.
      if (l && busy && s.chief.circle.roles[l]==inner_circle::Archetype::Unchosen) return false;
      bool hasMembers=false;
      for (int i=0;i<int(circleMaskSize*8);++i) {
        if (!(s.masks[l][i/8] & (1u<<(i%8)))) continue;
        hasMembers=true;
        if (i>=tribe::slots || !present(i) || !busy) return false;
        bool group=activity(s,l)==Activity::Mentoring || activity(s,l)==Activity::Warleading ||
                   activity(s,l)==Activity::WarRecovery;
        if (!group || ((!s.legacyGroup || l!=0) && ownerIn(s,i)!=int(l))) return false;
        for (unsigned k=0;k<l;++k) if (s.has(k,i)) return false;
      }
      if ((activity(s,l)==Activity::Mentoring || activity(s,l)==Activity::Warleading ||
           activity(s,l)==Activity::WarRecovery) && !hasMembers && !warband::recruitment(leaderPracticeIn(s,l))) return false;
      if (activity(s,l)==Activity::Mentoring || activity(s,l)==Activity::Warleading ||
          activity(s,l)==Activity::WarRecovery)
        for (int i=0;i<tribe::slots;++i)
          if (s.has(l,i)!=(l==0 && s.legacyGroup ? present(i) : ownerIn(s,i)==int(l))) return false;
    }
    if (s.legacyGroup && !s.chief.busy()) return false;
    // An old cohort may include appointed leaders. They are reserved too.
    for (unsigned l=1;l<4;++l)
      if (s.busy(l) && s.has(0,s.chief.circle.followers[l-1])) return false;
    return true;
  }
  void migrateLegacy(CircleState &s) {
    for (int i=0;i<tribe::slots;++i) if (present(i)) {
      s.members[i].whole=s.chief.cohortPractice();
      s.members[i].quarter=s.members[i].whole==UINT64_MAX ? 0 : s.chief.warCredit%4;
    }
    for (unsigned l=1;l<4;++l) {
      uint8_t slot=s.chief.circle.followers[l-1];
      if (slot!=inner_circle::vacant && present(slot)) s.members[slot].role=s.chief.circle.roles[l];
    }
    s.legacyGroup=s.chief.busy();
    if (s.chief.groupBusy()) {
      for (int i=0;i<tribe::slots;++i) if (present(i)) s.mark(0,i);
    }
  }

  void usePresentSlots(const CircleState &s) {
    followerCount_=0;
    for (int i=0;i<tribe::slots;++i) {
      followers[i]=(s.presentSlots[i/8] & (1u<<(i%8)))!=0;
      followerCount_+=followers[i];
    }
  }
  bool canLevel() const {
    return !state.leveled && !anyBusy() && !state.rivalRally &&
      state.world.leader==living_world::noPatrol &&
      state.encounters.phase==living_encounters::Phase::Idle &&
      state.coop.phase==rival_coop::Phase::Idle;
  }
  Outcome levelRoster(uint64_t mono) {
    if (!canLevel()) return Outcome::Rejected;
    next=state;
    unsigned retained=0;
    for (auto slot:state.chief.circle.followers)
      if (slot!=inner_circle::vacant && inner_circle::isRecruit(slot)) ++retained;
    for (int i=0;i<tribe::slots;++i) if (present(i)) {
      auto &m=next.members[i];
      if (++retained>15) {
        next.presentSlots[i/8]&=uint8_t(~(1u<<(i%8)));
#ifdef KING_GAME_146
        next.rescue.rescued[i/8]&=uint8_t(~(1u<<(i%8)));
#endif
        m=Member{};
      } else {
        // Keep earned general practice while returning rescued scouts to base art.
        m.role=inner_circle::Archetype::Unchosen;
        memset(m.matching,0,sizeof m.matching);
      }
    }
    for (unsigned l=1;l<4;++l) {
      auto &slot=next.chief.circle.followers[l-1];
      if (slot!=inner_circle::vacant && slot<tribe::slots) {
        slot=inner_circle::vacant;
        next.chief.circle.roles[l]=inner_circle::Archetype::Unchosen;
        next.work[l-1]=Work{};
      }
    }
    next.leveled=true;
    usePresentSlots(next);
    return persist(mono,true);
  }
  bool advanceOne(CircleState &s,unsigned l,uint64_t elapsed) {
    Activity a=activity(s,l);
    if (a==Activity::Idle) return false;
    if (elapsed<remaining(s,l)) {
      if (!l) s.chief.remaining-=uint32_t(elapsed);
      else s.work[l-1].remaining-=uint32_t(elapsed);
      return false;
    }
    bool award=a==Activity::Training || a==Activity::Mentoring || a==Activity::Duel || a==Activity::Warleading;
    const Combat &combat=l ? s.work[l-1].combat : s.chief.combat;
    uint64_t quarters= a==Activity::Warleading ? combatReward(combat) : 4;
    if (award && l) {
      int slot=s.chief.circle.followers[l-1];
      if (slot!=inner_circle::vacant)
        memberAt(s,slot).credit(a==Activity::Duel || a==Activity::Warleading ? combatReward(combat) : 4);
    }
    if (award && (a==Activity::Mentoring || a==Activity::Warleading)) {
      for (int i=0;i<tribe::slots;++i) if (s.has(l,i)) {
        s.members[i].credit(quarters);
        if (a==Activity::Mentoring && (l || !s.legacyGroup)) {
          auto role=s.chief.circle.roles[l];
          if (inner_circle::validArchetype(role) &&
              (s.members[i].role==inner_circle::Archetype::Unchosen || s.members[i].role==role)) {
            uint8_t &n=s.members[i].matching[unsigned(role)-1];
            if (n<roleSessions) ++n;
          }
        }
      }
    }
    if (!l) {
      bool done=advance(s.chief,elapsed);
      if (!s.chief.busy()) { s.clear(0); s.legacyGroup=false; }
      return done;
    }
    auto &w=s.work[l-1];
    State phase;
    phase.activity=w.activity; phase.duration=w.duration; phase.remaining=w.remaining;
    phase.anchor=w.anchor; phase.combat=w.combat; phase.lastResult=w.lastResult;
    bool done=advance(phase,elapsed);
    w.activity=phase.activity; w.duration=phase.duration; w.remaining=phase.remaining;
    w.anchor=phase.anchor; w.combat=phase.combat; w.lastResult=phase.lastResult;
    if (!w.busy()) s.clear(l);
    return done;
  }
  bool advanceAll(const uint64_t elapsed[4],uint64_t tribalElapsed=0) {
    bool completed=false;
    for (unsigned l=0;l<4;++l) completed=advanceOne(next,l,elapsed[l]) || completed;
    if (next.tribalBusy()) {
      auto award=tribal_combat::advance(next.tribal,tribalElapsed);
      if (award.quarters) {
        if (next.tribal.result==tribal_combat::Result::Won) {
          if (next.tribalWins!=UINT32_MAX) ++next.tribalWins;
          living_legendary::unlock(next.legends,{next.interceptions,next.defenses,next.tribalWins});
        }
        next.chief.warCredit=sumPractice(next.chief.warCredit,award.quarters);
        for (int i=0;i<tribe::slots;++i) if (present(i)) next.members[i].credit(award.quarters);
        for (unsigned l=1;l<4;++l)
          if (next.chief.circle.followers[l-1]==inner_circle::recruitId(l))
            next.recruits[l-1].credit(award.quarters);
        completed=true;
      }
      if (!next.tribalBusy()) next.tribalAnchor=0;
    }
    return completed;
  }
  patrol_policy::Context patrolContext(const CircleState &s) const {
    uint8_t busy=0;
    for (unsigned l=0;l<4;++l) if (s.busy(l)) busy|=uint8_t(1u<<l);
    using P=living_encounters::Phase;
    auto e=s.encounters.phase==P::Pending ? patrol_policy::Encounter::Pending :
      s.encounters.phase==P::Hostile ? patrol_policy::Encounter::Hostile :
      s.encounters.phase==P::Welcome ? patrol_policy::Encounter::Friendly : patrol_policy::Encounter::None;
    return {s.chief.circle,busy,s.tribalBusy(),e};
  }
  uint8_t presentMask(const CircleState &s) const {
    uint8_t mask=0;
    for (unsigned l=0;l<4;++l)
      if ((!l || s.chief.circle.followers[l-1]!=inner_circle::vacant) &&
          inner_circle::validArchetype(s.chief.circle.roles[l])) mask|=uint8_t(1u<<l);
    return mask;
  }
  uint8_t readyPower(const CircleState &s,uint16_t (&power)[4]) const {
    uint8_t mask=presentMask(s);
    for (unsigned l=0;l<4;++l) {
      if (!(mask & (1u<<l)) || s.busy(l) || s.worldRecovery[l]) {
        mask &= uint8_t(~(1u<<l)); continue;
      }
      unsigned count=warband::recruitment(leaderPracticeIn(s,l));
      for (int i=0;i<tribe::slots;++i) count+=ownerIn(s,i)==int(l);
      power[l]=uint16_t(playerPower(leaderPracticeIn(s,l),groupPracticeIn(s,l),count>1000 ? 1000 : count)
        + living_world::patrolBonus(s.world,l));
    }
    return mask;
  }
  static living_legendary::EnemyId enemyFor(living_encounters::Id id) {
    return living_encounters::enemyId(id);
  }
  void creditGroup(CircleState &s,unsigned l,uint8_t quarters) {
    if (!quarters || l>=4) return;
    if (!l) s.chief.warCredit=sumPractice(s.chief.warCredit,quarters);
    else {
      auto slot=s.chief.circle.followers[l-1];
      if (slot!=inner_circle::vacant) memberAt(s,slot).credit(quarters);
    }
    for (int i=0;i<tribe::slots;++i) if (ownerIn(s,i)==int(l)) s.members[i].credit(quarters);
  }
  void settleDefense() {
    auto &d=next.defense;
    if (!living_defense::terminal(d)) return;
    if (living_defense::won(d)) {
      if (d.phase==living_defense::Phase::InterceptWon) {
        if (next.interceptions!=UINT32_MAX) ++next.interceptions;
      } else if (next.defenses!=UINT32_MAX) ++next.defenses;
      living_legendary::recordVictory(next.legends,d.enemy);
      living_legendary::unlock(next.legends,{next.interceptions,next.defenses,next.tribalWins});
    }
    for (unsigned l=0;l<4;++l) {
      creditGroup(next,l,living_defense::rewardQuarters(d,l));
      if (living_defense::needsRecovery(d,l)) next.worldRecovery[l]=120;
    }
    living_encounters::finishHostile(next.encounters,next.encounters.serial);
    d=living_defense::State{}; next.sceneRemaining=0;
  }
  bool advanceTo(uint64_t mono,bool displayBusy=true) {
    uint64_t left=mono-observed;
    const auto initialPhase=next.encounters.phase;
    const bool suspended=next.tribalBusy();
    bool done=false;
    do {
      using P=living_encounters::Phase;
      const bool scene=next.encounters.phase==P::Welcome || next.encounters.phase==P::Hostile;
      uint64_t step=left;
      if (scene && step>next.sceneRemaining) step=next.sceneRemaining;
      if (next.world.leader>=4 || !next.worldRecovery[next.world.leader])
        patrol_policy::advanceRunning(next.world,patrolContext(next),step);
      for (auto &r:next.worldRecovery) r=step>=r ? 0 : uint16_t(r-step);
      uint64_t elapsed[4]={step,step,step,step};
      done=advanceAll(elapsed,step) || done;
      if (next.encounters.phase==P::Hostile) {
        uint16_t power[4]={}; uint8_t ready=readyPower(next,power);
        living_defense::joinReady(next.defense,ready,power);
      }
      if (scene) {
        next.sceneRemaining-=uint16_t(step);
        if (!next.sceneRemaining) {
          if (next.encounters.phase==P::Welcome) {
            auto award=living_encounters::finishFriendly(next.encounters,next.encounters.serial);
            for (unsigned l=0;l<4;++l) if (award.recipients & (1u<<l))
              creditGroup(next,l,award.quarters);
          } else {
            uint16_t power[4]={}; uint8_t ready=readyPower(next,power);
            living_defense::finishPhase(next.defense,ready,power);
            if (living_defense::terminal(next.defense)) settleDefense();
            else next.sceneRemaining=30;
          }
          done=true;
        }
      }
      left-=step;
      if (!step) break;
    } while (left);
    if (initialPhase==living_encounters::Phase::Idle)
      done=living_encounters::advance(next.encounters,mono-observed,suspended,
             displayBusy || !presentMask(next),next.legends.unlocked) || done;
    for (unsigned l=0;l<4;++l) if (!next.busy(l)) pendingAnchor[l]=0;
    return done;
  }
  void resetState() {
    memset(state.presentSlots,0,sizeof state.presentSlots); state.leveled=false;
#ifdef KING_GAME_146
    state.rescue=rescue_recruitment::State{};
#endif
    state.chief=State{};
    for (auto &m:state.members) m=Member{};
    for (auto &m:state.recruits) m=Member{};
    for (auto &w:state.work) w=Work{};
    memset(state.masks,0,sizeof state.masks);
    state.legacyGroup=false;
    state.tribal=tribal_combat::State{}; state.tribalAnchor=0;
    state.world=living_world::State{};
    state.encounters=living_encounters::initialize(origin ^ (uint32_t(seat)*0x9e3779b9u));
    state.defense=living_defense::State{}; state.legends=living_legendary::Records{};
    state.interceptions=state.defenses=state.tribalWins=0; state.sceneRemaining=0;
    state.rivalRally=state.lastRivalRelease=0; state.coop=rival_coop::State{};
  }
  void anchorActive(uint64_t utc,uint64_t mono) {
    for (unsigned l=0;l<4;++l) if (next.busy(l)) {
      // Until SNTP becomes trustworthy, retain a virtual checkpoint of the
      // old anchor. Its monotonic offset prevents double credit on another
      // reboot while preserving the opportunity to recover offline time.
      uint64_t a=utc;
      if (!a && pendingAnchor[l] && mono>=bootMono)
        a=sumPractice(pendingAnchor[l],mono-bootMono);
      setAnchor(l,a);
    }
    if (next.tribalBusy()) {
      uint64_t a=utc;
      if (!a && pendingAnchor[4] && mono>=bootMono)
        a=sumPractice(pendingAnchor[4],mono-bootMono);
      next.tribalAnchor=anchorFor(next.tribalAnchor,a);
    }
  }
  void setAnchor(unsigned l,uint64_t utc) {
    if (!l) next.chief.anchor=anchorFor(next.chief.anchor,utc);
    else next.work[l-1].anchor=anchorFor(next.work[l-1].anchor,utc);
  }
  bool reserve(unsigned l) {
#ifdef KING_GAME_146
    if (state.rescue.active()) return false;
#endif
    if (!l) return true;
    return !occupiedSlot(state.chief.circle.followers[l-1]);
  }
  void markGroup(unsigned l) {
    next.clear(l);
    for (int i=0;i<tribe::slots;++i) if (ownerIn(next,i)==int(l)) next.mark(l,i);
  }
public:
  explicit Session(Store &s):storage(s) {}
  Session(const Session &)=delete;
  Session &operator=(const Session &)=delete;
  bool ready() const { return ready_; }
#ifdef KING_GAME_146
  bool rescueActive() const { return ready_ && state.rescue.active(); }
  rescue_recruitment::State rescueAt(uint64_t mono) const {
    auto r=state.rescue;
    if (mono>=observed && r.remaining) {
      uint64_t elapsed=mono-observed;
      if (elapsed>=r.remaining) {
        if (r.phase==rescue_recruitment::Phase::Journey) {
          r.phase=rescue_recruitment::Phase::Captive; r.remaining=0;
        } else r.remaining=0;
      } else r.remaining-=uint16_t(elapsed);
    }
    return r;
  }
  bool canRescue() const {
    return ready_ && !anyBusy() && !state.rivalRally &&
      state.world.leader==living_world::noPatrol &&
      rescue_recruitment::target([this](int i){ return present(i); })>=0;
  }
  Outcome startRescue(uint64_t mono,uint64_t utc=0) {
    if (!canRescue() || mono<observed) return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (living_encounters::blocksActions(next.encounters) ||
        !rescue_recruitment::start(next.rescue,[this](int i){ return present(i); }))
      return Outcome::Rejected;
    return persist(mono);
  }
  Outcome freeRescue(uint64_t mono) {
    if (!rescueActive() || mono<observed) return Outcome::Rejected;
    next=state;
    if (!rescue_recruitment::freeCaptive(next.rescue)) return Outcome::Rejected;
    return persist(mono);
  }
#endif
  const State &current() const { return state.chief; }
  unsigned followerCount() const { return ready_ ? followerCount_ : 0; }
  bool presentFollower(int i) const { return ready_ && present(i); }
  uint64_t followerPractice(int i) const { return presentFollower(i) ? state.members[i].whole : 0; }
  unsigned followerQuarter(int i) const { return presentFollower(i) ? state.members[i].quarter : 0; }
  inner_circle::Archetype followerRole(int i) const {
    return presentFollower(i) ? state.members[i].role : inner_circle::Archetype::Unchosen;
  }
  unsigned roleProgress(int i,inner_circle::Archetype role) const {
    return presentFollower(i) && inner_circle::validArchetype(role) ?
      state.members[i].matching[unsigned(role)-1] : 0;
  }
  int owner(int i) const { return ready_ ? ownerIn(state,i) : -1; }
  unsigned groupCount(unsigned l) const {
    if (!ready_ || l>=4) return 0;
    unsigned n=0;
    for (int i=0;i<tribe::slots;++i) n+=ownerIn(state,i)==int(l);
    return n;
  }
  uint64_t groupPractice(unsigned l) const {
    return ready_ && l<4 ? groupPracticeIn(state,l) : 0;
  }
  bool leaderBusy(unsigned l) const {
    return ready_ && l<4 && (state.busy(l) || state.worldRecovery[l] ||
      state.tribalBusy() || state.world.leader==l);
  }
  bool tribalBusy() const { return ready_ && state.tribalBusy(); }
  const living_world::State &world() const { return state.world; }
  bool patrolActive() const { return ready_ && state.world.leader!=living_world::noPatrol; }
  bool worldLocked() const { return ready_ && living_encounters::blocksActions(state.encounters); }
  const living_encounters::State &encounter() const { return state.encounters; }
  const living_defense::State &defenseState() const { return state.defense; }
  const living_legendary::Records &legendRecords() const { return state.legends; }
  uint32_t interceptions() const { return state.interceptions; }
  uint32_t defenses() const { return state.defenses; }
  uint32_t tribalWins() const { return state.tribalWins; }
  uint16_t worldRecovery(unsigned l) const { return l<4 ? state.worldRecovery[l] : 0; }
  uint16_t sceneLeftAt(uint64_t mono) const {
    return mono>=observed && mono-observed>=state.sceneRemaining ? 0 :
      uint16_t(state.sceneRemaining-(mono>=observed ? mono-observed : 0));
  }
  uint32_t encounterDelayAt(uint64_t mono) const {
    const auto &e=state.encounters;
    if (state.rivalRally) return e.delay;
    return mono>=observed && mono-observed>=e.delay ? 0 :
      e.delay-uint32_t(mono>=observed ? mono-observed : 0);
  }
  const tribal_combat::State &tribalState() const { return state.tribal; }
  uint32_t tribalRemainingAt(uint64_t mono) const {
    uint32_t left=state.tribal.remaining;
    return mono>=observed ? (mono-observed>=left ? 0 : left-uint32_t(mono-observed)) : left;
  }
  bool activityMember(unsigned l,int slot) const {
    return ready_ && l<4 && state.busy(l) && state.has(l,slot);
  }
  bool anyBusy() const {
    if (!ready_) return false;
#ifdef KING_GAME_146
    if (state.rescue.active()) return true;
#endif
    if (state.tribalBusy()) return true;
    if (worldLocked()) return true;
    for (auto r:state.worldRecovery) if (r) return true;
    for (unsigned l=0;l<4;++l) if (state.busy(l)) return true;
    return false;
  }
  Activity leaderActivity(unsigned l) const { return ready_ ? activity(state,l) : Activity::Idle; }
  const Combat &leaderCombat(unsigned l) const {
    static const Combat empty{};
    return !ready_ || l>=4 ? empty : l ? state.work[l-1].combat : state.chief.combat;
  }
  CombatResult leaderResult(unsigned l) const {
    return !ready_ || l>=4 ? CombatResult::None : l ? state.work[l-1].lastResult : state.chief.lastResult;
  }
  uint32_t leaderRemaining(unsigned l) const { return ready_ ? remaining(state,l) : 0; }
  uint32_t leaderDuration(unsigned l) const {
    return !ready_ ? 0 : l==0 ? state.chief.duration : l<4 ? state.work[l-1].duration : 0;
  }
  uint32_t leaderRemainingAt(unsigned l,uint64_t mono) const {
    uint32_t left=leaderRemaining(l);
    return state.rivalRally ? left :
      mono>=observed ? (mono-observed>=left ? 0 : left-uint32_t(mono-observed)) : left;
  }
  unsigned leaderProgressAt(unsigned l,uint64_t mono) const {
    uint32_t d=leaderDuration(l), left=leaderRemainingAt(l,mono);
    return d && left<=d ? unsigned(uint64_t(d-left)*100/d) : 0;
  }
  uint64_t leaderPractice(unsigned l) const {
    if (!ready_ || !leaderExists(l)) return 0;
    return leaderPracticeIn(state,l);
  }
  bool occupiedSlot(int i) const {
    if (!ready_ || !present(i)) return false;
    if (state.tribalBusy()) return true;
    for (unsigned l=0;l<4;++l) if (state.worldRecovery[l] &&
        (appointed(state,i)==int(l) || ownerIn(state,i)==int(l))) return true;
    if (state.world.leader<4 && (appointed(state,i)==int(state.world.leader) ||
        ownerIn(state,i)==int(state.world.leader))) return true;
    int l=appointed(state,i);
    if (l>=0 && state.busy(unsigned(l))) return true;
    for (unsigned k=0;k<4;++k) if (state.busy(k) && state.has(k,i)) return true;
    return false;
  }
  bool occupied(int i) const { return i==0 ? leaderBusy(0) : occupiedSlot(i-1); }
  bool eligible(int i) const {
    return presentFollower(i) && appointed(state,i)<0 &&
      state.members[i].whole>=inner_circle::appointmentPractice;
  }
  bool canAppointRecruit(unsigned position) const {
#ifdef KING_GAME_146
    (void)position;
    return false; // Only a rescued, individually eligible follower may be appointed.
#else
    return ready_ && !anyBusy() && state.world.leader==living_world::noPatrol && position>=1 && position<4 &&
      state.chief.circle.roles[0]!=inner_circle::Archetype::Unchosen &&
      state.chief.circle.followers[position-1]==inner_circle::vacant &&
      state.chief.leaderPractice()>=inner_circle::appointmentPractice*position;
#endif
  }
  Outcome appointRecruit(unsigned position,inner_circle::Archetype role,bool confirmed) {
    if (!confirmed || !canAppointRecruit(position) || !inner_circle::validArchetype(role))
      return Outcome::Rejected;
    next=state;
    if (!inner_circle::confirmLeaderArchetype(next.chief.circle.roles,position,role,true))
      return Outcome::Rejected;
    next.chief.circle.followers[position-1]=inner_circle::recruitId(position);
    auto &m=next.recruits[position-1];
    m=Member{}; m.whole=inner_circle::appointmentPractice; m.role=role;
    return persist(observed);
  }

  bool open(uint8_t deviceSeat,bool handoffReady,uint64_t mono,uint64_t utc=0,
            bool allowInitialize=false,bool requirePristine=false) {
    using namespace save_migration;
    ready_=false; memset(pendingAnchor,0,sizeof pendingAnchor);
    bootMono=mono;
    if (!handoffReady || (deviceSeat!=1 && deviceSeat!=2 && deviceSeat!=3)) return false;
    ReadOnly readonly(storage);
    if (run(readonly,deviceSeat)!=Result::AlreadyMigrated) return false;
    uint8_t archive[envelopeSize]; size_t n=0;
    if (storage.read(destinationKey,archive,sizeof archive,n)!=Read::Found ||
        !validEnvelope(archive,n,deviceSeat) || archive[17]!=tribe::Home) return false;
    seat=deviceSeat; origin=get32(archive+envelopeSize-4); followerCount_=0;
    for (int i=0;i<tribe::slots;++i) {
      uint8_t id=archive[16+6+i]; followers[i]=id && !(id & tribe::lost); followerCount_+=followers[i];
    }
    Read r=storage.read(key,encoded,sizeof encoded,n);
    resetState();
    bool upgrade=false, importArchive=false;
    if (r==Read::Error) return false;
    if (r==Read::Missing) {
      if (!allowInitialize) return false;
      upgrade=true; importArchive=true;
    } else if (n==circleRecordSize || n==circleV12RecordSize || n==circleV11RecordSize || n==circleV10RecordSize || n==circleV9RecordSize || n==circleV8RecordSize || n==circleV7RecordSize || n==circleV6RecordSize || n==circleV5RecordSize) {
      if (!decodeCircle(encoded,n,seat,origin,state)) return false;
      upgrade=n!=circleRecordSize;
    } else {
      if (!decode(encoded,n,seat,origin,state.chief) ||
          (!followerCount_ && (state.chief.mentoring || state.chief.warCredit || state.chief.groupBusy())))
        return false;
      for (auto slot:state.chief.circle.followers)
        if (slot!=inner_circle::vacant && !present(slot)) return false;
      migrateLegacy(state); upgrade=true; importArchive=true;
    }
    if (importArchive && !memcmp(archive,"GVS4",4)) {
        state.leveled=true;
        for (int i=0;i<tribe::slots;++i) if (present(i)) {
          auto id=archive[16+6+i] & ~tribe::lost;
          constexpr int art[]={42,40,43,48};
          for (unsigned r=0;r<4;++r) if (id==art[r]) {
            state.members[i].role=inner_circle::Archetype(r+1);
            state.members[i].matching[r]=roleSessions;
          }
        }
    }
    if (r==Read::Found && (n==circleRecordSize || n==circleV12RecordSize)) {
      for (int i=0;i<int(circleMaskSize*8);++i)
        if ((state.presentSlots[i/8] & (1u<<(i%8))) &&
            (i>=tribe::slots || (!present(i)
#ifdef KING_GAME_146
             && !state.rescue.has(i)
#endif
            ))) return false;
#ifdef KING_GAME_146
      for (int i=0;i<tribe::slots;++i)
        if ((state.rescue.has(i) && !(state.presentSlots[i/8] & (1u<<(i%8)))) ||
            (state.rescue.active() && state.rescue.target==i &&
             (state.presentSlots[i/8] & (1u<<(i%8))))) return false;
#endif
      usePresentSlots(state);
    } else {
      for (int i=0;i<tribe::slots;++i) if (present(i))
        state.presentSlots[i/8]|=uint8_t(1u<<(i%8));
    }
    if (!validateMembers(state) || (requirePristine && !state.pristine())) return false;
    next=state; observed=mono;
    if (upgrade && persist(mono,false,true)==Outcome::StorageError) return false;
    ready_=true;
    if (state.rivalRally || !anyBusy()) return true;
#ifdef KING_GAME_146
    if (state.rescue.active()) return true; // Resume from the running-time checkpoint.
#endif
    uint64_t elapsed[4]={};
    for (unsigned l=0;l<4;++l) if (state.busy(l)) {
      uint64_t a=anchor(state,l);
      if (!utc) pendingAnchor[l]=a;
      else if (a && utc>=a) elapsed[l]=utc-a;
      setAnchor(l,utc ? utc : a);
    }
    uint64_t tribalElapsed=0;
    if (state.tribalBusy()) {
      uint64_t a=state.tribalAnchor;
      if (!utc) pendingAnchor[4]=a;
      else if (a && utc>=a) tribalElapsed=utc-a;
      next.tribalAnchor=utc ? anchorFor(a,utc) : a;
    }
    bool done=advanceAll(elapsed,tribalElapsed);
    return persist(mono,done)!=Outcome::StorageError;
  }

  uint64_t rivalRallyId() const { return ready_ ? state.rivalRally : 0; }
  bool rivalRallyReady() const {
    if (!ready_ || state.rivalRally || state.coop.phase!=rival_coop::Phase::Idle || !rallyEligible(state))
      return false;
    for (unsigned l=0;l<4;++l) if (pendingAnchor[l]) return false;
    return true;
  }
  Outcome beginRivalRally(uint64_t id,uint64_t mono,uint64_t utc=0) {
    if (!id || !rivalRallyReady() || id==state.lastRivalRelease || mono<observed)
      return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!rallyEligible(next)) return Outcome::Rejected;
    next.rivalRally=id;
    next.chief.anchor=0;
    for (auto &w:next.work) w.anchor=0;
    for (unsigned l=0;l<4;++l) pendingAnchor[l]=0;
    return persist(mono);
  }
  Outcome endRivalRally(uint64_t id,uint64_t mono,uint64_t utc=0) {
    if (!ready_ || !id || mono<observed) return Outcome::Rejected;
    if (!state.rivalRally && state.lastRivalRelease==id) return Outcome::Unchanged;
    if (state.rivalRally!=id || !rallyEligible(state)) return Outcome::Rejected;
    if (state.coop.phase!=rival_coop::Phase::Idle && state.coop.phase!=rival_coop::Phase::Complete)
      return Outcome::Rejected;
    next=state;
    if (next.coop.phase==rival_coop::Phase::Complete && !rival_coop::clear(next.coop)) return Outcome::Rejected;
    next.rivalRally=0; next.lastRivalRelease=id;
    anchorActive(utc,mono);
    return persist(mono,false,false,true);
  }

  const rival_coop::State &rivalCoop() const { return state.coop; }
  Outcome prepareCoopOffer(uint64_t id,uint64_t peer,rival_coop::Enemy enemy,uint16_t power,
                           uint8_t die,uint64_t mono,uint64_t utc=0) {
    if (!rivalRallyReady() || !id || id==state.lastRivalRelease || mono<observed)
      return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!rallyEligible(next) || !rival_coop::prepareOffer(next.coop,peer,enemy,power,die,next.legends))
      return Outcome::Rejected;
    next.rivalRally=id; next.chief.anchor=0;
    for (auto &w:next.work) w.anchor=0;
    for (unsigned l=0;l<4;++l) pendingAnchor[l]=0;
    return persist(mono);
  }
  Outcome prepareCoopAccept(uint64_t id,uint64_t peer,uint64_t serial,rival_coop::Enemy enemy,
                            uint16_t peerPower,uint8_t peerDie,bool unlocked,uint16_t power,
                            uint8_t die,uint64_t mono,uint64_t utc=0) {
    if (!rivalRallyReady() || !id || id==state.lastRivalRelease || mono<observed)
      return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!rallyEligible(next) || !rival_coop::prepareAccept(next.coop,peer,serial,enemy,
          peerPower,peerDie,unlocked,power,die)) return Outcome::Rejected;
    next.rivalRally=id; next.chief.anchor=0;
    for (auto &w:next.work) w.anchor=0;
    for (unsigned l=0;l<4;++l) pendingAnchor[l]=0;
    return persist(mono);
  }
  Outcome bindCoop(uint64_t id,uint64_t peer,uint64_t localSerial,uint64_t peerSerial,
                   rival_coop::Enemy enemy,uint16_t power,uint8_t die,uint64_t mono,bool commit=false) {
    if (!ready_ || !id || state.rivalRally!=id || mono<observed) return Outcome::Rejected;
    next=state;
    bool ok=commit ? rival_coop::commit(next.coop,peer,localSerial,peerSerial,enemy,power,die)
                   : rival_coop::bind(next.coop,peer,localSerial,peerSerial,enemy,power,die);
    if (!ok) return Outcome::Rejected;
    return persist(commit && state.coop.phase==rival_coop::Phase::Prepared ? mono : observed,false,false,true);
  }
  Outcome markCoopAcknowledged(uint64_t id,uint64_t peer,uint64_t localSerial,uint64_t peerSerial) {
    if (!ready_ || !id || state.rivalRally!=id) return Outcome::Rejected;
    next=state;
    if (!rival_coop::markAcknowledged(next.coop,peer,localSerial,peerSerial)) return Outcome::Rejected;
    return persist(observed,false,false,true);
  }
  Outcome cancelCoopOffer(uint64_t id,uint64_t mono,uint64_t utc=0) {
    if (!ready_ || !id || state.rivalRally!=id || mono<observed ||
        !state.coop.originator || state.coop.peerSerial) return Outcome::Rejected;
    next=state;
    if (!rival_coop::clear(next.coop)) return Outcome::Rejected;
    next.rivalRally=0; next.lastRivalRelease=id; anchorActive(utc,mono);
    return persist(mono,false,false,true);
  }
  Outcome rejectCoop(uint64_t id,uint64_t peer,uint64_t localSerial,uint64_t peerSerial,
                     uint64_t mono,uint64_t utc=0) {
    if (!ready_ || !id || state.rivalRally!=id || mono<observed) return Outcome::Rejected;
    next=state;
    if (!rival_coop::rejected(next.coop,peer,localSerial,peerSerial)) return Outcome::Rejected;
    next.rivalRally=0; next.lastRivalRelease=id; anchorActive(utc,mono);
    return persist(mono,false,false,true);
  }
  Outcome chooseChief(inner_circle::Archetype role,bool confirmed) {
    if (!ready_ || !confirmed || anyBusy() || state.world.leader!=living_world::noPatrol ||
        state.chief.circle.roles[0]!=inner_circle::Archetype::Unchosen ||
        !inner_circle::validArchetype(role)) return Outcome::Rejected;
    next=state; next.chief.circle.roles[0]=role; return persist(observed);
  }
  Outcome appoint(unsigned position,int slot,inner_circle::Archetype role,bool confirmed) {
    using namespace inner_circle;
    if (!ready_ || !confirmed || anyBusy() || state.world.leader!=living_world::noPatrol || position<1 || position>3 ||
        state.chief.circle.followers[position-1]!=vacant || !eligible(slot) ||
        state.chief.circle.roles[0]==Archetype::Unchosen || !validArchetype(role) ||
        (state.members[slot].role!=Archetype::Unchosen && state.members[slot].role!=role))
      return Outcome::Rejected;
    next=state; next.chief.circle.followers[position-1]=uint8_t(slot);
    next.chief.circle.roles[position]=role;
    if (!next.chief.circle.valid()) return Outcome::Rejected;
    next.members[slot].role=role; return persist(observed);
  }
  Outcome confirmFollowerRole(int slot,inner_circle::Archetype role,bool confirmed) {
    if (!ready_ || worldLocked() || !confirmed || !present(slot) || appointed(state,slot)>=0 || occupiedSlot(slot) ||
        !inner_circle::validArchetype(role) || state.members[slot].role!=inner_circle::Archetype::Unchosen ||
        roleProgress(slot,role)<roleSessions) return Outcome::Rejected;
    next=state; next.members[slot].role=role; return persist(observed);
  }
  Outcome startSpecialist(unsigned l,uint32_t duration,bool available,uint64_t mono,uint64_t utc=0) {
    return startWork(l,duration,available,mono,utc,false);
  }
  Outcome startMentoring(unsigned l,uint32_t duration,bool available,uint64_t mono,uint64_t utc=0) {
    return startWork(l,duration,available,mono,utc,true);
  }
  Outcome startWork(unsigned l,uint32_t duration,bool available,uint64_t mono,uint64_t utc,bool mentoring) {
    if (!ready_ || worldLocked() || (l<4 && state.worldRecovery[l]) || state.tribalBusy() || state.world.leader==l || !available || !duration || mono<observed || !leaderExists(l) || state.busy(l) ||
        (l && state.chief.circle.roles[l]==inner_circle::Archetype::Unchosen) || !reserve(l))
      return Outcome::Rejected;
    bool hasGroup=mentoring && warband::recruitment(leaderPracticeIn(state,l));
    if (mentoring) for (int i=0;i<tribe::slots;++i) if (ownerIn(state,i)==int(l)) {
      hasGroup=true; if (occupiedSlot(i)) return Outcome::Rejected;
    }
    if (mentoring && !hasGroup) return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    Activity a=mentoring ? Activity::Mentoring : Activity::Training;
    if (!l) {
      next.chief.activity=a; next.chief.duration=next.chief.remaining=duration; next.chief.anchor=utc;
      next.chief.lastResult=CombatResult::None; next.legacyGroup=false;
    } else {
      auto &w=next.work[l-1]; w.activity=a; w.duration=w.remaining=duration; w.anchor=utc;
      w.lastResult=CombatResult::None;
    }
    if (mentoring) markGroup(l);
    pendingAnchor[l]=0;
    return persist(mono);
  }
  Outcome start(uint32_t duration,bool available,uint64_t mono,uint64_t utc=0,
                Activity a=Activity::Training) {
    if (a!=Activity::Training && a!=Activity::Mentoring) return Outcome::Rejected;
    return startWork(0,duration,available,mono,utc,a==Activity::Mentoring);
  }
  Outcome startCombat(unsigned l,bool group,unsigned skulls,uint8_t die,bool available,uint64_t mono,uint64_t utc) {
    if (!ready_ || worldLocked() || (l<4 && state.worldRecovery[l]) || state.tribalBusy() || state.world.leader==l || !available || !leaderExists(l) || state.busy(l) || !reserve(l) ||
        mono<observed || !skullChoice(skulls) || die<1 || die>6)
      return Outcome::Rejected;
    unsigned count=0;
    if (group) for (int i=0;i<tribe::slots;++i) if (ownerIn(state,i)==int(l)) {
      if (occupiedSlot(i)) return Outcome::Rejected;
      ++count;
    }
    if (group && !count && !warband::recruitment(leaderPracticeIn(state,l))) return Outcome::Rejected;
    if (group) {
      count+=warband::recruitment(leaderPracticeIn(state,l));
      // Match the bounded population contribution in warband::project.
      if (count>1000) count=1000;
    }
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (group) markGroup(l);
    CombatSupport support;
    if (group) for (int i=0;i<tribe::slots;++i) if (next.has(l,i)) support.add(next.members[i].role);
    Combat combat=rollCombat(group,skulls,die,leaderPracticeIn(next,l),groupPracticeIn(next,l),count,
                             next.chief.circle.roles[l],support);
    combat.player=uint16_t(combat.player+living_world::patrolBonus(next.world,l));
    Activity a=group ? Activity::Warleading : Activity::Duel;
    uint32_t seconds=fightSeconds(group,skulls);
    if (!l) {
      next.chief.activity=a; next.chief.combat=combat; next.chief.lastResult=CombatResult::None;
      next.chief.duration=next.chief.remaining=seconds; next.chief.anchor=utc;
      next.legacyGroup=false;
    } else {
      auto &w=next.work[l-1];
      w.activity=a; w.combat=combat; w.lastResult=CombatResult::None;
      w.duration=w.remaining=seconds; w.anchor=utc;
    }
    pendingAnchor[l]=0; return persist(mono);
  }
  Outcome startCombat(bool group,unsigned skulls,uint8_t die,bool available,uint64_t mono,uint64_t utc=0) {
    return startCombat(0,group,skulls,die,available,mono,utc);
  }
  Outcome startTribal(const uint16_t (&power)[4],unsigned skulls,uint8_t die,bool available,
                      uint64_t mono,uint64_t utc=0) {
    if (!ready_ || !available || anyBusy() || mono<observed) return Outcome::Rejected;
    uint8_t mask=0;
    for (unsigned l=0;l<4;++l)
      if (leaderExists(l) && state.chief.circle.roles[l]!=inner_circle::Archetype::Unchosen)
        mask|=uint8_t(1u<<l);
    next=state; anchorActive(utc,mono); advanceTo(mono);
    uint16_t boosted[4];
    for (unsigned l=0;l<4;++l) {
      if (!power[l]) return Outcome::Rejected;
      unsigned p=unsigned(power[l])+living_world::patrolBonus(next.world,l);
      boosted[l]=uint16_t(p>UINT16_MAX ? UINT16_MAX : p);
    }
    if (!tribal_combat::start(next.tribal,boosted,mask,skulls,die)) return Outcome::Rejected;
    next.tribalAnchor=utc; pendingAnchor[4]=0;
    return persist(mono);
  }
  Outcome assignPatrol(unsigned l,uint64_t mono,uint64_t utc=0) {
    if (!ready_ || worldLocked() || mono<observed || !leaderExists(l) || state.tribalBusy() ||
        (l<4 && state.worldRecovery[l]) ||
        state.busy(l) || state.chief.circle.roles[l]==inner_circle::Archetype::Unchosen ||
        state.world.leader!=living_world::noPatrol) return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!patrol_policy::assign(next.world,patrolContext(next),l)) return Outcome::Rejected;
    return persist(mono);
  }
  Outcome recallPatrol(uint64_t mono,uint64_t utc=0) {
    if (!ready_ || worldLocked() || mono<observed || state.tribalBusy() || state.world.leader==living_world::noPatrol)
      return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!patrol_policy::recall(next.world,patrolContext(next))) return Outcome::Rejected;
    return persist(mono);
  }
  Outcome rotatePatrol(unsigned l,uint64_t mono,uint64_t utc=0) {
    if (!ready_ || mono<observed || l>=4 || state.worldRecovery[l]) return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!patrol_policy::rotate(next.world,patrolContext(next),l)) return Outcome::Rejected;
    return persist(mono);
  }
  Outcome acknowledgeEncounter(uint64_t mono,uint64_t utc=0,bool displayBusy=false) {
    using P=living_encounters::Phase;
    if (!ready_ || mono<observed || displayBusy || state.encounters.phase!=P::Pending)
      return Outcome::Rejected;
    next=state; anchorActive(utc,mono); advanceTo(mono);
    if (!living_encounters::acknowledge(next.encounters,next.encounters.serial,presentMask(next),false))
      return Outcome::Rejected;
    if (next.encounters.phase==P::Welcome) next.sceneRemaining=8;
    else {
      uint16_t power[4]={}; uint8_t ready=readyPower(next,power);
      uint8_t patrol=next.world.leader;
      if (patrol>=4 || !(ready & (1u<<patrol))) patrol=living_world::noPatrol;
      uint8_t readiness=living_world::consumeForHostile(next.world);
      unsigned die=1+living_encounters::draw(next.encounters,6);
      if (!living_defense::begin(next.defense,enemyFor(next.encounters.id),readiness,die,patrol,ready,power))
        return Outcome::Rejected;
      next.sceneRemaining=patrol<4 ? 20 : 30;
      if (living_defense::terminal(next.defense)) settleDefense();
    }
    return persist(mono);
  }
  Outcome applyLeveling(uint64_t mono) {
    if (!ready_ || mono<observed || !canLevel()) return Outcome::Rejected;
    return levelRoster(mono);
  }
  Outcome checkpoint(uint64_t mono,uint64_t utc=0,bool displayBusy=false,bool runningWorld=false) {
    if (!ready_ || mono<observed) return Outcome::Rejected;
#ifdef KING_GAME_146
    if (state.rescue.active()) {
      next=state;
      const int target=next.rescue.target;
      bool completed=rescue_recruitment::advance(next.rescue,mono-observed);
      if (completed) {
        next.presentSlots[target/8]|=uint8_t(1u<<(target%8));
        next.members[target]=Member{};
      }
      auto result=persist(mono,completed);
      if (completed && result!=Outcome::StorageError) usePresentSlots(state);
      return result;
    }
#endif
    if (state.rivalRally) {
      using P=rival_coop::Phase;
      if (state.coop.phase!=P::Fighting && state.coop.phase!=P::Recovering)
        return Outcome::Rejected;
      next=state;
      auto award=rival_coop::advance(next.coop,mono-observed);
      if (award.settled) {
        for (unsigned l=0;l<4;++l) creditGroup(next,l,award.quarters);
        if (award.victory) rival_coop::record(next.legends,award);
      }
      return persist(mono,award.settled,false,true);
    }
    if ((!runningWorld && !anyBusy() && !patrolActive()))
      return Outcome::Rejected;
    next=state;
    anchorActive(utc,mono);
    bool done=advanceTo(mono,displayBusy);
    for (unsigned l=0;l<4;++l) if (!next.busy(l)) pendingAnchor[l]=0;
    return persist(mono,done);
  }
  Outcome synchronize(uint64_t mono,uint64_t utc) {
    if (state.rivalRally || !anyBusy() || !utc || mono<observed || mono<bootMono) return Outcome::Rejected;
    bool pending=false; uint64_t elapsed[4];
    for (unsigned l=0;l<4;++l) {
      elapsed[l]=mono-observed;
      if (state.busy(l) && pendingAnchor[l]) {
        pending=true;
        uint64_t bootElapsed=mono-bootMono;
        if (utc>=pendingAnchor[l] && utc-pendingAnchor[l]>=bootElapsed)
          elapsed[l]=sumPractice(elapsed[l],utc-pendingAnchor[l]-bootElapsed);
      }
    }
    uint64_t tribalElapsed=mono-observed;
    if (state.tribalBusy() && pendingAnchor[4]) {
      pending=true;
      uint64_t bootElapsed=mono-bootMono;
      if (utc>=pendingAnchor[4] && utc-pendingAnchor[4]>=bootElapsed)
        tribalElapsed=sumPractice(tribalElapsed,utc-pendingAnchor[4]-bootElapsed);
    }
    if (!pending) return Outcome::Rejected;
    next=state;
    anchorActive(utc,mono);
    for (unsigned l=0;l<4;++l) if (next.busy(l)) {
      if (pendingAnchor[l]) {
        uint64_t a=pendingAnchor[l];
        if (!l) next.chief.anchor=utc>=a ? utc : 0;
        else next.work[l-1].anchor=utc>=a ? utc : 0;
      }
      pendingAnchor[l]=0;
    }
    pendingAnchor[4]=0;
    bool done=advanceAll(elapsed,tribalElapsed); return persist(mono,done);
  }
  Outcome cancel(unsigned l,uint64_t mono,uint64_t utc=0) {
    if (!ready_ || worldLocked() || l>=4 || !state.busy(l) || mono<observed ||
        (activity(state,l)!=Activity::Training && activity(state,l)!=Activity::Mentoring))
      return Outcome::Rejected;
    next=state; anchorActive(utc,mono); bool done=advanceTo(mono);
    if (!l) { if (!next.chief.combatBusy()) { idle(next.chief); next.clear(0); next.legacyGroup=false; } }
    else { next.work[l-1].idle(); next.clear(l); }
    pendingAnchor[l]=0; return persist(mono,done);
  }
  Outcome cancel(uint64_t mono) { return cancel(0,mono); }
};

} // namespace chieftain
