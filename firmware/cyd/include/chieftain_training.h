#pragma once
// Host-testable training/persistence core. The live activation controller
// gates access on a committed archive and safe legacy handoff.
#include "save_migration.h"
#include "chieftain_combat.h"
#include "inner_circle.h"
#include "tribal_combat.h"
#include "living_world.h"
#include "warband_recruitment.h"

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
constexpr size_t circleRecordSize = circleV8RecordSize + livingWorldBytes;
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
  Member members[tribe::slots];
  Member recruits[3];
  Work work[3];
  uint8_t masks[4][circleMaskSize] = {};
  bool legacyGroup = false;
  tribal_combat::State tribal{};
  uint64_t tribalAnchor = 0;
  living_world::State world{};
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
    if (!chief.pristine()) return false;
    for (const auto &m : members) {
      if (m.whole || m.quarter || m.role != inner_circle::Archetype::Unchosen) return false;
      for (auto n : m.matching) if (n) return false;
    }
    for (auto &w : work) if (w.busy()) return false;
    return !legacyGroup && tribal.result==tribal_combat::Result::None && !tribalBusy() &&
      living_world::pristine(world);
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
  memcpy(out, "GVC9", 4); put16(out+4, 9);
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
  const bool v9=n==circleRecordSize && !memcmp(p,"GVC9",4) && get16(p+4)==9;
  if ((!v5 && !v6 && !v7 && !v8 && !v9) ||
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
    if (v6 || v7 || v8 || v9) {
      const uint8_t *c=p+circleCombatAt+i*circleCombatSize;
      w.combat={get16(c),get16(c+2),c[4],c[5]}; w.lastResult=CombatResult(c[6]);
      if (c[7] || c[8]) return false;
    } else if (w.activity!=Activity::Idle && w.activity!=Activity::Training &&
               w.activity!=Activity::Mentoring) return false;
    if (q[17] || !w.valid()) return false;
  }
  memcpy(s.masks,p+circleMasksAt,sizeof s.masks); s.legacyGroup=p[circleFlagsAt]!=0;
  s.tribal=tribal_combat::State{}; s.tribalAnchor=0;
  if (v7 || v8 || v9) {
    const uint8_t *t=p+tribalAt;
    s.tribal.phase=tribal_combat::Phase(t[0]); s.tribal.result=tribal_combat::Result(t[1]);
    s.tribal.fight={get32(t+2),get16(t+6),t[8],t[9]};
    s.tribal.remaining=get16(t+10); s.tribalAnchor=get64(t+12);
    if (!tribal_combat::valid(s.tribal) || (!s.tribalBusy() && s.tribalAnchor)) return false;
  }
  for (unsigned i=0;i<3;++i) {
    auto &m=s.recruits[i]; m=Member{};
    if (!v8 && !v9) continue;
    const uint8_t *q=p+recruitAt+i*circleMemberSize;
    m.whole=get64(q); m.quarter=q[8]; m.role=inner_circle::Archetype(q[9]);
    if (m.quarter>3 || (m.whole==UINT64_MAX && m.quarter) ||
        (m.role!=inner_circle::Archetype::Unchosen && !inner_circle::validArchetype(m.role))) return false;
    for (unsigned r=0;r<4;++r) {
      m.matching[r]=q[10+r]; if (m.matching[r]>roleSessions) return false;
    }
  }
  s.world=living_world::State{};
  if (v9) {
    const uint8_t *world=p+livingWorldAt;
    s.world.leader=world[0]; s.world.readiness=world[1]; s.world.remainder=world[2];
    if (world[3]) return false;
    for (unsigned l=0;l<4;++l) s.world.patrolSeconds[l]=get64(world+4+8*l);
    if (!living_world::valid(s.world)) return false;
  }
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
  Outcome persist(uint64_t mono,bool completed=false,bool force=false) {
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
  bool validateMembers(const CircleState &s) const {
    if (!living_world::valid(s.world)) return false;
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
  bool advanceTo(uint64_t mono) {
    uint64_t elapsed[4];
    for (auto &e:elapsed) e=mono-observed;
    bool done=advanceAll(elapsed,mono-observed);
    for (unsigned l=0;l<4;++l) if (!next.busy(l)) pendingAnchor[l]=0;
    return done;
  }
  void resetState() {
    state.chief=State{};
    for (auto &m:state.members) m=Member{};
    for (auto &m:state.recruits) m=Member{};
    for (auto &w:state.work) w=Work{};
    memset(state.masks,0,sizeof state.masks);
    state.legacyGroup=false;
    state.tribal=tribal_combat::State{}; state.tribalAnchor=0;
    state.world=living_world::State{};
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
    return ready_ && l<4 && (state.busy(l) || state.tribalBusy() || state.world.leader==l);
  }
  bool tribalBusy() const { return ready_ && state.tribalBusy(); }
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
    if (state.tribalBusy()) return true;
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
    return mono>=observed ? (mono-observed>=left ? 0 : left-uint32_t(mono-observed)) : left;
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
    return ready_ && !anyBusy() && state.world.leader==living_world::noPatrol && position>=1 && position<4 &&
      state.chief.circle.roles[0]!=inner_circle::Archetype::Unchosen &&
      state.chief.circle.followers[position-1]==inner_circle::vacant &&
      state.chief.leaderPractice()>=inner_circle::appointmentPractice*position;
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
    if (!handoffReady || (deviceSeat!=1 && deviceSeat!=2)) return false;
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
    bool upgrade=false;
    if (r==Read::Error) return false;
    if (r==Read::Missing) {
      if (!allowInitialize) return false;
      upgrade=true;
    } else if (n==circleRecordSize || n==circleV8RecordSize || n==circleV7RecordSize || n==circleV6RecordSize || n==circleV5RecordSize) {
      if (!decodeCircle(encoded,n,seat,origin,state)) return false;
      upgrade=n!=circleRecordSize;
    } else {
      if (!decode(encoded,n,seat,origin,state.chief) ||
          (!followerCount_ && (state.chief.mentoring || state.chief.warCredit || state.chief.groupBusy())))
        return false;
      for (auto slot:state.chief.circle.followers)
        if (slot!=inner_circle::vacant && !present(slot)) return false;
      migrateLegacy(state); upgrade=true;
    }
    if (!validateMembers(state) || (requirePristine && !state.pristine())) return false;
    next=state; observed=mono;
    if (upgrade && persist(mono,false,true)==Outcome::StorageError) return false;
    ready_=true;
    if (!anyBusy()) return true;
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
    if (!ready_ || !confirmed || !present(slot) || appointed(state,slot)>=0 || occupiedSlot(slot) ||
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
    if (!ready_ || state.tribalBusy() || state.world.leader==l || !available || !duration || mono<observed || !leaderExists(l) || state.busy(l) ||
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
    if (!ready_ || state.tribalBusy() || state.world.leader==l || !available || !leaderExists(l) || state.busy(l) || !reserve(l) ||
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
    next=state;
    if (!tribal_combat::start(next.tribal,power,mask,skulls,die)) return Outcome::Rejected;
    next.tribalAnchor=utc; pendingAnchor[4]=0;
    return persist(mono);
  }
  Outcome checkpoint(uint64_t mono,uint64_t utc=0) {
    if (!anyBusy() || mono<observed) return Outcome::Rejected;
    next=state;
    anchorActive(utc,mono);
    bool done=advanceTo(mono);
    for (unsigned l=0;l<4;++l) if (!next.busy(l)) pendingAnchor[l]=0;
    return persist(mono,done);
  }
  Outcome synchronize(uint64_t mono,uint64_t utc) {
    if (!anyBusy() || !utc || mono<observed || mono<bootMono) return Outcome::Rejected;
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
    if (!ready_ || l>=4 || !state.busy(l) || mono<observed ||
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
