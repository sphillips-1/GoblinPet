#include "multiplayer_features.h"
#include "rescue.h"
#include "activity_ota.h"
#include "warband.h"
// Included by camp_client.cpp after the shared display and input declarations.
// All local storage and TFT work runs on the loop task, sharing one SPI bus.
namespace localCamp {
using namespace tribe;
Save game;
Preferences storage;
ChiefNvs archiveStorage;
chief_activation::Activation activation(archiveStorage);
chief_activation::Mode saveMode = chief_activation::Mode::Blocked;
chief_activation::Clock trainingClock;
std::atomic<bool> syncedTime{false};
bool chiefScreen = false, openingChief = false;
// A volatile difficulty menu, never an occupied or partially started activity.
enum class CombatMenu { None, Duel, War };
CombatMenu combatMenu = CombatMenu::None;
// Menus are transient. Only a confirmed choice writes the save.
enum class CircleMenu { None, Root, Pick, Role, Confirm, Detail, Manage,
                        Follower, FollowerRole, FollowerConfirm,
                        FightMode, FightDifficulty, BattleView, More, Care,
                        TribalDifficulty, TribalView, World, Records, Trophies, Rivals };
CircleMenu circleMenu = CircleMenu::None;
bool circleWar = false;
bool circleRecruit = false, circleRecruitFromPick = false;
unsigned circlePosition = 0;
unsigned trophyPosition = 0;
int circleFollower = -1;
inner_circle::Archetype circleRole = inner_circle::Archetype::Unchosen;
bool circleFromCamp = false, circleRoleFromManage = false, circleDirect = false;
const char *circleCareMessage = "PET OR OFFER FOOD";
// Implemented alongside the LCD care state, after its declarations.
void careLeader(unsigned leader,const char *action);
uint64_t checkpointAt = 0, trustedUtc = 0;
bool checkpointTrusted = false;
activity_ota::Elapsed pendingElapsed;
activity_ota::Binding pendingBinding, lastActivityBinding;
bool pendingActivityTime = false, activityCheckpointKnown = false;
uint32_t activityCheckpointAt = 0;
constexpr uint32_t activityCheckpointMs = 30000;
const char *trainingMessage = "Ready to train";
void timeSynced(struct timeval *) { syncedTime.store(true); }
uint64_t monoSeconds() { return uint64_t(esp_timer_get_time()) / 1000000; }
bool legacy() { return saveMode == chief_activation::Mode::Legacy; }
bool trainingBusy() {
  return saveMode == chief_activation::Mode::Active &&
    activation.training.anyBusy();
}
bool followersBusy() {
  return false; // Individual slots are filtered by clearing::prepare.
}
int scoutArt(int slot) {
  if (slot<0 || slot>=tribe::slots) return 41;
  if (saveMode==chief_activation::Mode::Active) {
    auto role=activation.training.followerRole(slot);
    constexpr int art[]={42,40,43,48};
    return inner_circle::validArchetype(role) ? art[unsigned(role)-1] : 41;
  }
  return artClass(game.scouts[slot] & ~lost);
}
bool scoutAvailable(int slot) {
  if (slot<1 || slot>tribe::slots) return false;
  if (saveMode!=chief_activation::Mode::Active) return true;
  if (!activation.training.presentFollower(slot-1)) return false;
  if (activation.training.occupiedSlot(slot-1)) return false;
  // Appointed leaders have their own camp positions and must not also appear
  // as ordinary rotating scouts.
  for (auto assigned : activation.training.current().circle.followers)
    if (assigned==slot-1) return false;
  return true;
}
bool chiefAvailable() {
  return saveMode!=chief_activation::Mode::Active || !activation.training.leaderBusy(0);
}
const char *activityLabel() {
  switch (activation.training.current().activity) {
    case chieftain::Activity::Training: return "Training...";
    case chieftain::Activity::Mentoring: return "Mentoring...";
    case chieftain::Activity::Duel: return "Dueling...";
    case chieftain::Activity::Warleading: return "Battle...";
    case chieftain::Activity::DuelRecovery:
    case chieftain::Activity::WarRecovery: return "Resting...";
    default: return "Chief";
  }
}
uint32_t trainingLeft() {
  return activation.training.leaderRemainingAt(0,monoSeconds());
}
uint32_t leaderLeft(unsigned leader) {
  return activation.training.leaderRemainingAt(leader,monoSeconds());
}
unsigned trainingProgress(uint32_t left) {
  return chief_activation::progress(activation.training.current(), left);
}
Training training;
uint32_t trainingAt=0;
int trainingSlot=-1;
Merchant merchant;
unsigned winnings = 0;
int active = -1;
bool blocked = false, roster = false;
chieftain::Equipment chiefEquipment() {
  return saveMode == chief_activation::Mode::Active && !blocked
    ? chieftain::equipment(activation.training.current().leaderPractice())
    : chieftain::Equipment::Original;
}
bool combatView() {
  if (!chiefScreen || blocked) return false;
  if (circleMenu==CircleMenu::BattleView) {
    auto a=activation.training.leaderActivity(circlePosition);
    return a==chieftain::Activity::Duel || a==chieftain::Activity::Warleading;
  }
  return circleMenu==CircleMenu::None && activation.training.current().battling();
}
bool tribalView() {
  return chiefScreen && !blocked && circleMenu==CircleMenu::TribalView &&
    activation.training.tribalState().phase==tribal_combat::Phase::Fighting;
}
bool worldView() {
  return !blocked && saveMode==chief_activation::Mode::Active &&
    activation.training.worldLocked() && !combatView() && !tribalView();
}
bool canTribal() {
  if (saveMode!=chief_activation::Mode::Active || activation.training.anyBusy() ||
      activation.training.tribalBusy()) return false;
  const auto &r=activation.training.current().circle;
  for (auto slot:r.followers) if (slot==inner_circle::vacant) return false;
  return true;
}
unsigned combatLeader() { return circleMenu==CircleMenu::BattleView ? circlePosition : 0; }
uint32_t started = 0, lastSecond = UINT32_MAX;
const char *message = "";

unsigned distancePct() {
  return min(100u, unsigned((millis()-started)*100 / game.duration()));
}

bool commit(Save candidate) {
  if (!legacy()) return false;
  candidate.revision++;
  candidate.checksum = candidate.digest();
  const char *key = active == 0 ? "b" : "a";
  Save check;
  if (storage.putBytes(key, &candidate, sizeof(candidate)) != sizeof(candidate) ||
      storage.getBytes(key, &check, sizeof(check)) != sizeof(check) ||
      memcmp(&candidate, &check, sizeof(check)) || !check.valid(campSeat)) return false;
  game = check;
  active = active == 0 ? 1 : 0;
  started = millis();
  return true;
}

bool begin() {
  const char *name = campSeat == 3 ? "tribe-king" : campSeat == 1 ? "tribe-ant" : "tribe-cat";
  if (!archiveStorage.begin(name) || !storage.begin(name)) return false;
  saveMode = activation.inspect(campSeat);
  if (saveMode == chief_activation::Mode::Blocked) return false;
  if (!chief_activation::loadLegacy(archiveStorage, campSeat, game, active, legacy())) return false;
  started = millis();
  openingChief = !legacy();
  return true;
}

danger::Event event;
uint32_t phaseAt=0, remaining=0;
bool warning(){
  return legacy() && event.phase==danger::Warning && game.phase==Home && game.party()>1;
}
bool fighting(){return legacy() && event.phase==danger::Attack;}
bool occupied(){return legacy() && event.phase>=danger::Attack;}
bool saveEvent(const danger::Event &next){
  if(!legacy() || !next.valid(game) || storage.putBytes("danger1",&next,sizeof next)!=sizeof next){
    blocked=true;
    lastSecond=UINT32_MAX;
    return false;
  }
  if(next.phase!=event.phase) phaseAt=millis();
  event=next;
  lastSecond=UINT32_MAX;
  return true;
}
bool loadEvent(){
  phaseAt=millis();
  bool present = false;
  if (!chief_activation::loadDanger(archiveStorage, game, event, present)) return false;
  if (!present && !saveEvent(event)) return false;
  activity_ota::Elapsed elapsed;
  auto restored = activity_ota::restore(archiveStorage, game, event, elapsed);
  if (restored == activity_ota::Restore::Error) return false;
  if (restored == activity_ota::Restore::Restored) {
    const uint32_t now = millis();
    started = now - elapsed.journey;
    phaseAt = now - elapsed.danger;
    pendingElapsed = elapsed;
    pendingBinding = activity_ota::binding(game,event);
    pendingActivityTime = elapsed.utc != 0;
    lastActivityBinding = pendingBinding;
    activityCheckpointKnown = true;
    activityCheckpointAt = now;
  }
  return true;
}
uint32_t trainingUtc() {
  return trustedUtc > 1700000000 ? uint32_t(trustedUtc) : 0;
}
bool saveTraining(Training candidate) {
  candidate.checksum=candidate.digest();
  Training check;
  if (storage.putBytes("train1",&candidate,sizeof candidate)!=sizeof candidate ||
      storage.getBytes("train1",&check,sizeof check)!=sizeof check ||
      memcmp(&candidate,&check,sizeof check) || !check.valid()) return false;
  training=check;
  return true;
}
bool loadTraining() {
  trainingAt=millis();
  if (!storage.isKey("train1")) return true;
  return storage.getBytesLength("train1")==sizeof training &&
    storage.getBytes("train1",&training,sizeof training)==sizeof training && training.valid();
}
bool trainingPending() {
  for (auto role:training.role) if (role) return true;
  return false;
}
bool migrateIfReady() {
  if (game.format>=roleSave || game.phase!=Home || event.phase>danger::Warning) return true;
  Save backup;
  if (!storage.isKey("prelevel") &&
      storage.putBytes("prelevel",&game,sizeof game)!=sizeof game) return false;
  if (storage.getBytesLength("prelevel")!=sizeof backup ||
      storage.getBytes("prelevel",&backup,sizeof backup)!=sizeof backup ||
      !backup.valid(campSeat) || backup.format>=roleSave) return false;
  Save candidate=game;
  if (!migrateRoles(candidate) || !commit(candidate)) return false;
  message="Tribe ready for training.";
  lastSecond=UINT32_MAX;
  return true;
}
int nextBase(int after) {
  for (int n=1;n<=slots;++n) {
    int i=(after+n)%slots;
    if (game.scouts[i]==baseGoblin && !training.role[i]) return i;
  }
  return -1;
}
void serviceTraining() {
  uint32_t now=millis(), seconds=(now-trainingAt)/1000;
  if (!seconds) return;
  trainingAt+=seconds*1000;
  if (!trainingPending() || game.format!=roleSave) return;
  Training next=training;
  bool checkpoint=next.advance(seconds,trainingUtc());
  if (checkpoint && !saveTraining(next)) { blocked=true; return; }
  if (!checkpoint) training=next;
  if (game.phase!=Home || occupied()) return;
  next=training;
  Save candidate=game;
  bool graduates=false;
  for (int i=0;i<slots;++i) {
    if (!next.role[i]) continue;
    if (game.scouts[i]==(baseGoblin|lost)) continue;
    if (game.scouts[i]!=baseGoblin) { next.clear(i); continue; }
    if (!next.left[i] && train(candidate,i,next.role[i]-1)) {
      next.clear(i); graduates=true;
    }
  }
  if (graduates) {
    if (!commit(candidate)) { blocked=true; return; }
    message="A goblin graduated!";
    lastSecond=UINT32_MAX;
  }
  if (memcmp(&next,&training,sizeof next) && !saveTraining(next)) blocked=true;
}
bool canActivate() {
  return legacy() && !blocked && !nearby::visible && !merchant.open &&
    game.format==roleSave && !trainingPending() &&
    chief_activation::handoff(game, event, true);
}
bool otaSafe() {
  // Recovery of a journal or an unhealthy save is not a gameplay phase.
  // Every healthy gameplay activity is eligible for authenticated OTA.
  return !blocked && !openingChief;
}
unsigned releasePhase() { return openingChief || trainingBusy() || nearby::visible ? 4 : unsigned(game.phase); }
void handleOutcome(chieftain::Outcome outcome, uint64_t mono) {
  if (outcome == chieftain::Outcome::StorageError) { blocked = true; lastSecond = UINT32_MAX; return; }
  if (outcome == chieftain::Outcome::Rejected) return;
  checkpointAt = mono;
  checkpointTrusted=bool(trustedUtc);
  if (outcome == chieftain::Outcome::Completed &&
      activation.training.current().lastResult == chieftain::CombatResult::None)
    trainingMessage = "Great practice!";
  lastSecond = UINT32_MAX;
}

bool circleAssigned(int slot) {
  for (auto assigned : activation.training.current().circle.followers)
    if (assigned == slot) return true;
  return false;
}
bool appointmentRoleAvailable(inner_circle::Archetype role, int slot) {
  if (!inner_circle::validArchetype(role)) return false;
  for (auto used : activation.training.current().circle.roles) if (used==role) return false;
  const auto earned=activation.training.followerRole(slot);
  return earned==inner_circle::Archetype::Unchosen || earned==role;
}
bool appointableFollower(int slot) {
  if (!activation.training.eligible(slot) || circleAssigned(slot)) return false;
  for (unsigned r=1;r<=4;++r)
    if (appointmentRoleAvailable(inner_circle::Archetype(r),slot)) return true;
  return false;
}
int nextEntourage(int from, int direction) {
  for (int n=1;n<=tribe::slots;++n) {
    const int slot=(from+direction*n+2*tribe::slots)%tribe::slots;
    if (activation.training.owner(slot)==int(circlePosition)) return slot;
  }
  return -1;
}
bool hasEntourage(unsigned leader) {
  return warband::project(activation.training,leader).population>1;
}
bool leaderAvailable(unsigned leader) {
  if (leader>=4 || activation.training.tribalBusy() || activation.training.leaderBusy(leader)) return false;
  if (!leader) return true;
  const auto slot=activation.training.current().circle.followers[leader-1];
  return slot!=inner_circle::vacant && !activation.training.occupiedSlot(slot);
}
bool followerRoleReady(int slot, inner_circle::Archetype role) {
  return slot>=0 && !activation.training.occupiedSlot(slot) &&
    activation.training.followerRole(slot)==inner_circle::Archetype::Unchosen &&
    activation.training.roleProgress(slot,role)>=chieftain::roleSessions;
}
bool anyFollowerRole(int slot) {
  for (unsigned i=1;i<=4;++i)
    if (followerRoleReady(slot,inner_circle::Archetype(i))) return true;
  return false;
}
void checkpointTraining(bool force);
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
void rivalUiOpen();
void rivalUiCommand(const char *action,uint64_t mono);
void rivalUiDescribe(Player &p);
void rivalUiTick();
#endif
uint32_t circleDuration(unsigned leader, bool mentoring) {
  return chieftain::practiceDuration(mentoring ? chief_activation::mentoringSeconds :
    chief_activation::trainingSeconds,activation.training.leaderPractice(leader),
    mentoring ? activation.training.groupPractice(leader) : 0);
}
int nextCircleFollower(int from, int direction) {
  for (int n=1;n<=tribe::slots;++n) {
    const int slot=(from+direction*n+2*tribe::slots)%tribe::slots;
    if (appointableFollower(slot)) return slot;
  }
  return -1;
}
void selectCirclePosition(unsigned position) {
  using inner_circle::Archetype;
  if (position>=4) return;
  const auto &roster=activation.training.current().circle;
  circlePosition=position;
  circleFollower=-1; circleRole=Archetype::Unchosen;
  circleRecruit=circleRecruitFromPick=false;
  circleRoleFromManage=false;
  if (circlePosition && trainingBusy() &&
      roster.followers[circlePosition-1]==inner_circle::vacant) {
    circleMenu=CircleMenu::Detail;
  } else if (!circlePosition) {
    circleMenu=CircleMenu::Manage;
  } else if (roster.followers[circlePosition-1]!=inner_circle::vacant) {
    circleFollower=roster.followers[circlePosition-1]; circleMenu=CircleMenu::Manage;
  } else if (roster.roles[0]!=Archetype::Unchosen &&
             (circleFollower=nextCircleFollower(-1,1))>=0) circleMenu=CircleMenu::Pick;
  else circleMenu=CircleMenu::Detail;
}
void openLeader(unsigned position) {
  if (position>=4 || legacy() || blocked || roster || nearby::visible) return;
  chiefScreen=true; circleFromCamp=true; circleDirect=true;
  combatMenu=CombatMenu::None;
  selectCirclePosition(position);
  lastSecond=UINT32_MAX;
}
void circleCommand(const char *action, uint64_t mono) {
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
  if (circleMenu==CircleMenu::Rivals) {
    if (multiplayer::enabled) rivalUiCommand(action,mono);
    return;
  }
#endif
  using inner_circle::Archetype;
  const auto &roster=activation.training.current().circle;
  if (!strcmp(action,"icback")) {
    if (circleDirect && (circleMenu==CircleMenu::Manage || circleMenu==CircleMenu::Pick ||
                         circleMenu==CircleMenu::Detail)) {
      circleMenu=CircleMenu::None; chiefScreen=false; circleFromCamp=circleDirect=false;
    } else if (circleMenu==CircleMenu::World) {
      circleMenu=CircleMenu::None; chiefScreen=false; circleFromCamp=circleDirect=false;
    } else if (circleMenu==CircleMenu::Records) {
      circleMenu=CircleMenu::World;
    } else if (circleMenu==CircleMenu::Trophies) {
      circleMenu=CircleMenu::Records;
    } else if (circleMenu==CircleMenu::Root) {
      circleMenu=CircleMenu::None;
      if (circleFromCamp) { chiefScreen=false; circleFromCamp=false; }
    }
    else if (circleMenu==CircleMenu::More) circleMenu=CircleMenu::Manage;
    else if (circleMenu==CircleMenu::Care || circleMenu==CircleMenu::Follower) circleMenu=CircleMenu::More;
    else if (circleMenu==CircleMenu::BattleView || circleMenu==CircleMenu::FightMode ||
             circleMenu==CircleMenu::TribalView)
      circleMenu=CircleMenu::Manage;
    else if (circleMenu==CircleMenu::FightDifficulty || circleMenu==CircleMenu::TribalDifficulty)
      circleMenu=CircleMenu::FightMode;
    else if (circleMenu==CircleMenu::Confirm) circleMenu=CircleMenu::Role;
    else if (circleMenu==CircleMenu::Role && circleRecruit) {
      circleMenu=circleRecruitFromPick ? CircleMenu::Pick : CircleMenu::Detail;
      circleRecruit=circleRecruitFromPick=false;
    }
    else if (circleMenu==CircleMenu::Role && circleRoleFromManage) {
      circleRoleFromManage=false; circleMenu=CircleMenu::More;
    }
    else if (circleMenu==CircleMenu::Role && circlePosition) circleMenu=CircleMenu::Pick;
    else if (circleMenu==CircleMenu::FollowerConfirm) circleMenu=CircleMenu::FollowerRole;
    else if (circleMenu==CircleMenu::FollowerRole) circleMenu=CircleMenu::Follower;
    else circleMenu=CircleMenu::Root;
    return;
  }
  if (circleMenu==CircleMenu::World) {
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
    if (multiplayer::enabled && !strcmp(action,"worldrivals")) { circleMenu=CircleMenu::Rivals; rivalUiOpen(); return; }
#endif
    if (!strcmp(action,"worldrecords")) circleMenu=CircleMenu::Records;
    else if (!strcmp(action,"worldpatrol")) {
      const unsigned leader=activation.training.world().leader;
      if (leader<4) { circleDirect=true; selectCirclePosition(leader); }
      else { circleFromCamp=true; circleMenu=CircleMenu::Root; }
    }
    return;
  }
  if (circleMenu==CircleMenu::Records && !strcmp(action,"worldtrophies")) {
    trophyPosition=0; circleMenu=CircleMenu::Trophies; return;
  }
  if (circleMenu==CircleMenu::Trophies) {
    if (!strcmp(action,"worldnext")) trophyPosition=(trophyPosition+1)%living_legendary::legendCount;
    if (!strcmp(action,"worldprev"))
      trophyPosition=(trophyPosition+living_legendary::legendCount-1)%living_legendary::legendCount;
    return;
  }
  if (circleMenu==CircleMenu::Root && strlen(action)==3 && !strncmp(action,"ic",2) &&
      action[2]>='0' && action[2]<='3') {
    selectCirclePosition(unsigned(action[2]-'0'));
    return;
  }
  if ((circleMenu==CircleMenu::Pick || circleMenu==CircleMenu::Detail) &&
      !strcmp(action,"icrecruit") && activation.training.canAppointRecruit(circlePosition)) {
    circleRecruitFromPick=circleMenu==CircleMenu::Pick;
    circleRecruit=true; circleMenu=CircleMenu::Role;
    return;
  }
  if (circleMenu==CircleMenu::Pick) {
    if (!strcmp(action,"icprev")) circleFollower=nextCircleFollower(circleFollower,-1);
    else if (!strcmp(action,"icnext")) circleFollower=nextCircleFollower(circleFollower,1);
    else if (!strcmp(action,"icpick") && circleFollower>=0 &&
             activation.training.eligible(circleFollower) && !circleAssigned(circleFollower))
      circleMenu=CircleMenu::Role;
    return;
  }
  if (circleMenu==CircleMenu::Role && strlen(action)==4 && !strncmp(action,"icr",3) &&
      action[3]>='1' && action[3]<='4') {
    auto role=Archetype(action[3]-'0');
    if (circleRecruit ? !inner_circle::validArchetype(role) :
        circlePosition ? !appointmentRoleAvailable(role,circleFollower) :
        role!=Archetype::Unchosen && roster.roles[0]!=Archetype::Unchosen) return;
    if (circleRecruit) for (auto used:roster.roles) if (used==role) return;
    circleRole=role; circleMenu=CircleMenu::Confirm;
    return;
  }
  if (circleMenu==CircleMenu::Confirm && !strcmp(action,"icx")) {
    auto result=circleRecruit ? activation.training.appointRecruit(circlePosition,circleRole,true) :
                circlePosition ? activation.training.appoint(circlePosition,circleFollower,circleRole,true)
                               : activation.training.chooseChief(circleRole,true);
    handleOutcome(result,mono);
    if (result==chieftain::Outcome::Saved) {
      if (circleRecruit) {
        circleRecruit=circleRecruitFromPick=false;
        selectCirclePosition(circlePosition);
        return;
      }
      if (circleDirect && circlePosition) selectCirclePosition(circlePosition);
      else circleMenu=circleRoleFromManage ? CircleMenu::More : CircleMenu::Root;
      circleRoleFromManage=false;
    }
    return;
  }
  if (circleMenu==CircleMenu::Manage) {
    if (!strcmp(action,"icmore")) {
      circleMenu=CircleMenu::More;
    } else if (!strcmp(action,"icfight") &&
               leaderAvailable(circlePosition)) {
      circleMenu=CircleMenu::FightMode;
    } else if (!strcmp(action,"ictribview") && activation.training.tribalBusy()) {
      circleMenu=CircleMenu::TribalView;
    } else if (!strcmp(action,"icview") &&
               (activation.training.leaderActivity(circlePosition)==chieftain::Activity::Duel ||
                activation.training.leaderActivity(circlePosition)==chieftain::Activity::Warleading)) {
      circleMenu=CircleMenu::BattleView;
    } else if (!strcmp(action,"icpatrol") || !strcmp(action,"icrecall") || !strcmp(action,"icrotate")) {
      const auto result=!strcmp(action,"icpatrol") ? activation.training.assignPatrol(circlePosition,mono,trustedUtc)
        : !strcmp(action,"icrotate") ? activation.training.rotatePatrol(circlePosition,mono,trustedUtc)
        : activation.training.recallPatrol(mono,trustedUtc);
      handleOutcome(result,mono);
    } else if (!strcmp(action,"ictrain") || !strcmp(action,"icmentor") || !strcmp(action,"iccancel")) {
      // Advance every clock before changing one leader's activity.
      checkpointTraining(true);
      if (blocked) return;
      mono=monoSeconds();
      const bool mentoring=!strcmp(action,"icmentor");
      const uint32_t seconds=circleDuration(circlePosition,mentoring);
      auto result=!strcmp(action,"iccancel") ? activation.training.cancel(circlePosition,mono,trustedUtc) :
        mentoring ? activation.training.startMentoring(circlePosition,seconds,true,mono,trustedUtc) :
                    activation.training.startSpecialist(circlePosition,seconds,true,mono,trustedUtc);
      handleOutcome(result,mono);
    }
    return;
  }
  if (circleMenu==CircleMenu::More) {
    if (!strcmp(action,"icrole") && !circlePosition && !trainingBusy() &&
        roster.roles[0]==Archetype::Unchosen) {
      circleRoleFromManage=true; circleMenu=CircleMenu::Role;
    } else if (!strcmp(action,"icchief") && !circlePosition) {
      circleMenu=CircleMenu::None; circleFromCamp=circleDirect=false;
    } else if (!strcmp(action,"icpeople")) {
      circleFollower=nextEntourage(-1,1);
      if (circleFollower>=0) circleMenu=CircleMenu::Follower;
    } else if (!strcmp(action,"iccare")) {
      circleCareMessage="PET OR OFFER FOOD"; circleMenu=CircleMenu::Care;
    }
    return;
  }
  if (circleMenu==CircleMenu::Care && (!strcmp(action,"icpet") || !strcmp(action,"icberry") ||
                                     !strcmp(action,"icsoup"))) {
    if (leaderAvailable(circlePosition)) {
      careLeader(circlePosition,action);
      circleCareMessage="THAT WAS LOVELY!";
    }
    return;
  }
  if (circleMenu==CircleMenu::FightMode) {
    if (!strcmp(action,"ictribal") && canTribal()) circleMenu=CircleMenu::TribalDifficulty;
    else if (!strcmp(action,"icduel") || (!strcmp(action,"icwar") && hasEntourage(circlePosition))) {
      circleWar=!strcmp(action,"icwar"); circleMenu=CircleMenu::FightDifficulty;
    }
    return;
  }
  if (circleMenu==CircleMenu::TribalDifficulty) {
    unsigned skulls=!strcmp(action,"iceasy") ? 1 : !strcmp(action,"ichard") ? 2 :
                    !strcmp(action,"icdead") ? 3 : 0;
    if (!skulls || !canTribal()) return;
    checkpointTraining(true);
    if (blocked) return;
    mono=monoSeconds();
    uint16_t power[4];
    for (unsigned i=0;i<4;++i) power[i]=warband::project(activation.training,i).power;
    auto result=activation.training.startTribal(power,skulls,1+esp_random()%6,true,mono,trustedUtc);
    handleOutcome(result,mono);
    if (result==chieftain::Outcome::Saved) circleMenu=CircleMenu::TribalView;
    return;
  }
  if (circleMenu==CircleMenu::FightDifficulty) {
    unsigned skulls=!strcmp(action,"iceasy") ? 1 : !strcmp(action,"ichard") ? 2 :
                    !strcmp(action,"icdead") ? 3 : 0;
    if (!skulls) return;
    checkpointTraining(true);
    if (blocked) return;
    mono=monoSeconds();
    auto result=activation.training.startCombat(circlePosition,circleWar,skulls,
      1+esp_random()%6,true,mono,trustedUtc);
    handleOutcome(result,mono);
    if (result==chieftain::Outcome::Saved) circleMenu=CircleMenu::BattleView;
    return;
  }
  if (circleMenu==CircleMenu::Follower) {
    if (!strcmp(action,"icprev")) circleFollower=nextEntourage(circleFollower,-1);
    else if (!strcmp(action,"icnext")) circleFollower=nextEntourage(circleFollower,1);
    else if (!strcmp(action,"icpick") && anyFollowerRole(circleFollower))
      circleMenu=CircleMenu::FollowerRole;
    return;
  }
  if (circleMenu==CircleMenu::FollowerRole && strlen(action)==4 && !strncmp(action,"icr",3) &&
      action[3]>='1' && action[3]<='4') {
    auto role=Archetype(action[3]-'0');
    if (followerRoleReady(circleFollower,role)) {
      circleRole=role; circleMenu=CircleMenu::FollowerConfirm;
    }
    return;
  }
  if (circleMenu==CircleMenu::FollowerConfirm && !strcmp(action,"icx")) {
    checkpointTraining(true);
    if (blocked) return;
    mono=monoSeconds();
    auto result=activation.training.confirmFollowerRole(circleFollower,circleRole,true);
    handleOutcome(result,mono);
    if (result==chieftain::Outcome::Saved) circleMenu=CircleMenu::Follower;
  }
}
void checkpointTraining(bool force = false) {
  if (blocked || saveMode!=chief_activation::Mode::Active) return;
  uint64_t mono = monoSeconds();
#ifdef KING_GAME_146
  if (activation.training.rescueActive()) {
    const auto saved=activation.training.rescueAt(0);
    const auto now=activation.training.rescueAt(mono);
    if (force || mono-checkpointAt>=60 || now.phase!=saved.phase ||
        (now.phase==rescue_recruitment::Phase::Return && !now.remaining))
      handleOutcome(activation.training.checkpoint(mono,trustedUtc,false,true),mono);
    return;
  }
#endif
  auto leveled=activation.training.applyLeveling(mono);
  if (leveled!=chieftain::Outcome::Rejected) {
    handleOutcome(leveled,mono);
    lastSecond=UINT32_MAX;
    if (blocked) return;
  }
  auto synced = activation.training.synchronize(mono, trustedUtc);
  if (synced != chieftain::Outcome::Rejected) {
    handleOutcome(synced, mono);
    if (blocked) return;
  }
  if (activation.training.rivalRallyId()) {
    const auto phase=activation.training.rivalCoop().phase;
    if ((phase==rival_coop::Phase::Fighting || phase==rival_coop::Phase::Recovering) &&
        (force || mono-checkpointAt>=15))
      handleOutcome(activation.training.checkpoint(mono,trustedUtc,false,true),mono);
    return;
  }
  uint64_t elapsed = mono - checkpointAt;
  uint32_t nearest=UINT32_MAX;
  const auto &encounter=activation.training.encounter();
  if (encounter.phase==living_encounters::Phase::Idle && !activation.training.tribalBusy())
    nearest=activation.training.encounterDelayAt(mono);
  if (!nearest && (combatView() || tribalView())) nearest=UINT32_MAX;
  if (encounter.phase==living_encounters::Phase::Welcome ||
      encounter.phase==living_encounters::Phase::Hostile)
    nearest=activation.training.sceneLeftAt(mono);
  for (unsigned l=0;l<4;++l) if (activation.training.worldRecovery(l))
    nearest=min(nearest,uint32_t(activation.training.worldRecovery(l)));
  if (activation.training.tribalBusy())
    nearest=activation.training.tribalRemainingAt(mono);
  else for (unsigned leader=0;leader<4;++leader)
    if (activation.training.leaderActivity(leader)!=chieftain::Activity::Idle)
      nearest=min(nearest,leaderLeft(leader));
  constexpr uint32_t circleCheckpointSeconds=60;
  if (force || !nearest || elapsed>=circleCheckpointSeconds ||
      bool(trustedUtc)!=checkpointTrusted)
    handleOutcome(activation.training.checkpoint(mono, trustedUtc, combatView() || tribalView(),true), mono);
}
// Called on the game loop by ArduinoOTA's authenticated start callback,
// before any application image bytes are written. No live action can run
// during the synchronous update; never advance or cancel legacy rewards here.
void recoverActivityTime();
bool checkpointForOta() {
  if (!otaSafe()) return false;
  if (legacy()) {
    const uint32_t now = millis();
    trustedUtc = trainingClock.sample(monoSeconds(), uint64_t(time(nullptr)), syncedTime.load());
    recoverActivityTime();
    return activity_ota::checkpoint(archiveStorage,game,event,now,started,phaseAt,trustedUtc);
  }
  const uint64_t mono = monoSeconds();
  trustedUtc = trainingClock.sample(mono, uint64_t(time(nullptr)), syncedTime.load());
  checkpointTraining(true);
  return !blocked && activation.training.ready();
}
// A delayed SNTP response may establish offline time after the legacy timer
// has already resumed. Never apply it to a different phase or roster.
void recoverActivityTime() {
  if (!pendingActivityTime) return;
  if (!(pendingBinding == activity_ota::binding(game,event))) {
    pendingActivityTime = false; return;
  }
  if (!trustedUtc) return;
  auto credited = pendingElapsed;
  activity_ota::creditOffline(credited,game,event,trustedUtc,monoSeconds());
  started -= credited.journey - pendingElapsed.journey;
  phaseAt -= credited.danger - pendingElapsed.danger;
  pendingActivityTime = false;
  activityCheckpointKnown = false; // persist the newly trusted anchor this tick
}
void checkpointLegacyActivity() {
  if (!legacy() || blocked) return;
  if (!activity_ota::timed(game,event)) { activityCheckpointKnown = false; return; }
  auto current = activity_ota::binding(game,event);
  uint32_t now = millis();
  if (activityCheckpointKnown && current == lastActivityBinding &&
      now - activityCheckpointAt < activityCheckpointMs) return;
  if (!activity_ota::checkpoint(archiveStorage,game,event,now,started,phaseAt,trustedUtc)) {
    blocked = true; lastSecond = UINT32_MAX; return;
  }
  lastActivityBinding = current; activityCheckpointAt = now; activityCheckpointKnown = true;
}
bool openChief(bool requested, uint64_t mono, uint64_t utc) {
  // Until successful Active publication, never return to legacy writes.
  openingChief = false;
#ifdef KING_GAME_146
  const uint32_t recoveryStarted=millis();
  Serial.printf("King training recovery start: stack free=%u\n",
                unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
  if (!activation.open(campSeat, requested, mono, utc)) {
#ifdef KING_GAME_146
    Serial.printf("King training recovery failed after %u ms, stack free=%u\n",
                  unsigned(millis()-recoveryStarted), unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
    saveMode = chief_activation::Mode::Blocked; blocked = true; lastSecond = UINT32_MAX; return false;
  }
#ifdef KING_GAME_146
  Serial.printf("King training recovery complete after %u ms, stack free=%u\n",
                unsigned(millis()-recoveryStarted), unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
  saveMode = chief_activation::Mode::Active;
  game.gold = 0; // display-only projection; original banks remain untouched.
  merchant = Merchant{};
  event = danger::Event{}; event.finish(); // display-only; danger1 remains untouched.
  checkpointAt = mono;
  checkpointTrusted=bool(utc);
  if (requested) { circleMenu=CircleMenu::Root; circleFromCamp=false; }
  lastSecond = UINT32_MAX;
  return true;
}
void updateDanger(){
  static uint32_t checked=UINT32_MAX;
  uint32_t now=millis();
  if(checked!=UINT32_MAX && now-checked<200) return;
  checked=now;
  auto next=event;
  time_t utc=time(nullptr);
  tm local{};
  bool synced=utc>1700000000 && localtime_r(&utc,&local);
  if(synced){
    uint32_t day=local.tm_year*366+local.tm_yday;
    next.calendar(day,local.tm_hour*3600+local.tm_min*60+local.tm_sec,
                  day!=event.day?esp_random():0);
  }
  uint32_t age=now-phaseAt;
  if(fighting() && age>=10000) next.phase=danger::Missing;
  if(event.phase==danger::Rescue){
    remaining=danger::rescueSeconds-min(uint32_t(age/1000),danger::rescueSeconds);
    if(synced){
      if(!next.deadline) next.deadline=utc+remaining;
      remaining=utc>=next.deadline?0:min(remaining,uint32_t(next.deadline-utc));
    }
    if(!remaining){
      next.finish();
      message="Everyone is home!";
    }
  }
  if(memcmp(&event,&next,sizeof event)) saveEvent(next);
}

void describe(Player &p, unsigned seconds) {
  p.revision = game.revision;
#ifdef KING_GAME_146
  if (activation.training.rescueActive()) {
    if (activation.training.rescueAt(monoSeconds()).phase==rescue_recruitment::Phase::Captive)
      p.options[p.count++]=Option{"rescuefree","Free goblin"};
    return;
  }
#endif
  strlcpy(p.name, campSeat == 3 ? "Rowanvale" : campSeat == 1 ? "Pipmere" : "Iriwick", sizeof(p.name));
  if (worldView()) {
    if (activation.training.encounter().phase==living_encounters::Phase::Pending)
      p.options[p.count++]=Option{"worldack","Acknowledge"};
    return;
  }
  if (blocked) {
    strcpy(p.lines, "Save unavailable. Progress paused.\nCheck storage or firmware.\n");
    return;
  }
  if (openingChief) {
    strcpy(p.lines, "Opening saved training...\n");
    return;
  }
  if (chiefScreen) {
    if (circleMenu != CircleMenu::None) {
      const auto &roster = activation.training.current().circle;
      auto add = [&](const char *action, const char *label) {
        Option &o = p.options[p.count++];
        strlcpy(o.action, action, sizeof o.action);
        strlcpy(o.label, label, sizeof o.label);
      };
      if (circleMenu == CircleMenu::Rivals) {
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
        if (multiplayer::enabled) rivalUiDescribe(p);
#endif
        return;
      }
      if (circleMenu == CircleMenu::World) {
        add("worldpatrol","PATROL"); add("worldrecords","RECORDS");
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
        if (multiplayer::enabled) add("worldrivals","RIVALS");
#endif
      } else if (circleMenu == CircleMenu::Records) {
        add("worldtrophies","TROPHIES");
      } else if (circleMenu == CircleMenu::Trophies) {
        add("worldprev","PREVIOUS"); add("worldnext","NEXT");
      } else if (circleMenu == CircleMenu::Root) {
        add("ic0", "CHIEF"); add("ic1", "LIEUTENANT 1");
        add("ic2", "LIEUTENANT 2"); add("ic3", "LIEUTENANT 3");
      } else if (circleMenu == CircleMenu::Pick) {
        add("icprev", "PREVIOUS"); add("icpick", "SELECT SCOUT"); add("icnext", "NEXT");
        if (activation.training.canAppointRecruit(circlePosition)) add("icrecruit","RECRUIT LEADER");
      } else if (circleMenu == CircleMenu::Detail) {
        if (activation.training.canAppointRecruit(circlePosition)) add("icrecruit","RECRUIT LEADER");
      } else if (circleMenu == CircleMenu::Role) {
        constexpr const char *actions[] = {"icr1","icr2","icr3","icr4"};
        constexpr const char *labels[] = {"MELEE","RANGED","STEALTH","MAGIC"};
        for (unsigned i=0;i<4;++i) {
          bool used=false;
          for (auto role : roster.roles) used |= unsigned(role)==i+1;
          if (!used && (circleRecruit || !circlePosition || appointmentRoleAvailable(inner_circle::Archetype(i+1),circleFollower)))
            add(actions[i], labels[i]);
        }
      } else if (circleMenu == CircleMenu::Confirm || circleMenu == CircleMenu::FollowerConfirm)
        add("icx", "CONFIRM");
      else if (circleMenu == CircleMenu::Manage) {
        if (leaderAvailable(circlePosition)) {
          add("ictrain", "TRAIN");
          if (hasEntourage(circlePosition)) add("icmentor", "MENTOR");
          add("icfight", "FIGHT");
          if (!activation.training.patrolActive() &&
              roster.roles[circlePosition]!=inner_circle::Archetype::Unchosen &&
              !activation.training.tribalBusy()) add("icpatrol","PATROL");
          else if (activation.training.patrolActive() &&
              roster.roles[circlePosition]!=inner_circle::Archetype::Unchosen &&
              !activation.training.tribalBusy()) add("icrotate","ROTATE PATROL");
        } else {
          if (activation.training.tribalBusy()) add("ictribview","VIEW TRIBE");
          if (activation.training.world().leader==circlePosition &&
              !activation.training.tribalBusy()) add("icrecall","RECALL PATROL");
          auto activity=activation.training.leaderActivity(circlePosition);
          if (activity==chieftain::Activity::Training || activity==chieftain::Activity::Mentoring)
            add("iccancel", "CANCEL");
          if (activity==chieftain::Activity::Duel || activity==chieftain::Activity::Warleading)
            add("icview", "VIEW FIGHT");
        }
        add("icmore", "MORE");
      } else if (circleMenu == CircleMenu::More) {
        if (hasEntourage(circlePosition)) add("icpeople", "ENTOURAGE");
        if (leaderAvailable(circlePosition) && !inner_circle::isRecruit(circleFollower))
          add("iccare", "CARE");
        if (!circlePosition) {
          if (roster.roles[0]==inner_circle::Archetype::Unchosen && !trainingBusy())
            add("icrole", "CHOOSE ROLE");
          add("icchief", "CHIEF ACTIONS");
        }
      } else if (circleMenu == CircleMenu::Care) {
        add("icpet","PET"); add("icberry","BERRIES"); add("icsoup","SOUP");
      } else if (circleMenu == CircleMenu::FightMode) {
        add("icduel","DUEL");
        if (hasEntourage(circlePosition)) add("icwar","BATTLE");
        if (canTribal()) add("ictribal","TRIBAL");
      } else if (circleMenu == CircleMenu::FightDifficulty || circleMenu == CircleMenu::TribalDifficulty) {
        add("iceasy","EASY"); add("ichard","HARD"); add("icdead","DEADLY");
      } else if (circleMenu == CircleMenu::Follower) {
        add("icprev","PREVIOUS");
        if (anyFollowerRole(circleFollower)) add("icpick","CHOOSE ROLE");
        add("icnext","NEXT");
      } else if (circleMenu == CircleMenu::FollowerRole) {
        constexpr const char *actions[] = {"icr1","icr2","icr3","icr4"};
        constexpr const char *labels[] = {"MELEE","RANGED","STEALTH","MAGIC"};
        for (unsigned i=0;i<4;++i)
          if (followerRoleReady(circleFollower,inner_circle::Archetype(i+1))) add(actions[i],labels[i]);
      }
      add("icback", "BACK");
      return;
    }
    if (legacy()) p.options[p.count++] = Option{"activate", "Begin"};
    else if (activation.training.leaderBusy(0)) {
      if (!activation.training.current().combatBusy())
        p.options[p.count++] = Option{"stoptrain", "Cancel"};
    } else if (combatMenu != CombatMenu::None) {
      p.options[p.count++] = Option{"easy", "Easy"};
      p.options[p.count++] = Option{"hard", "Hard"};
      p.options[p.count++] = Option{"deadly", "Deadly"};
      p.options[p.count++] = Option{"fightback", "Back"};
    } else {
      p.options[p.count++] = Option{"train", "Train"};
      if (activation.training.groupCount(0)) p.options[p.count++] = Option{"mentor", "Mentor"};
      p.options[p.count++] = Option{"duel", "Duel"};
      if (activation.training.groupCount(0)) p.options[p.count++] = Option{"war", "Battle"};
      p.options[p.count++] = Option{"circle", "Circle"};
    }
    if (combatMenu == CombatMenu::None) p.options[p.count++] = Option{"chiefback", "Back"};
    snprintf(p.lines, sizeof p.lines, "%u\n", seconds); // refresh progress while selected
    return;
  }
  if (!legacy() && !roster) {
    p.options[p.count++] = Option{"circleopen", "Circle"};
    p.options[p.count++] = Option{"worldopen", "World"};
    p.options[p.count++] = Option{"tribe", "Tribe"};
#ifdef KING_GAME_146
    if (activation.training.canRescue()) p.options[p.count++] = Option{"rescueopen", "Dungeon"};
#endif
    snprintf(p.lines, sizeof p.lines, "%u\n", seconds);
    return;
  }
  if (game.phase == Home) {
    if(occupied()){
      const char *names[]={"Minotaur","Flame Golem","Demon"};
      if(event.phase==danger::Missing){
        snprintf(p.lines,sizeof p.lines,"%s took %u scout(s)!\nRescue the whole group in 15 minutes.\n",
                 names[event.monster],event.count);
        p.options[p.count++]=Option{"rescue","Rescue scouts"};
      }else if(event.phase==danger::Rescue){
        p.onExpedition=true;
        rescue::describe(p.card,event,game,seconds);
        const char *titles[]={"Follow the trail","Rescue","Freeing scouts","Heading home"};
        snprintf(p.lines,sizeof p.lines,"%s - %s - %u:%02u\n",
                 titles[rescue::stage(seconds)],names[event.monster],seconds/60,seconds%60);
      }
      return;
    }
    if (nearby::visible) return nearby::describe(p);
    if (roster) {
      if (legacy() && trainingSlot>=0 && game.scouts[trainingSlot]==baseGoblin) {
        snprintf(p.lines,sizeof p.lines,"Train goblin %d - %s\nChoose a training archetype.\n",
                 trainingSlot+1,bosses[trainingSlot].name);
        for (unsigned r=0;r<4;++r) {
          auto &o=p.options[p.count++];
          snprintf(o.action,sizeof o.action,"role%u",r);
          strlcpy(o.label,roleNames[r],sizeof o.label);
        }
        p.options[p.count++]=Option{"trainnext","Next base goblin"};
        p.options[p.count++]=Option{"trainback","Back to tribe"};
        return;
      }
      unsigned heads=game.party();
      if (!legacy()) {
        heads=1+activation.training.followerCount();
        for (auto slot:activation.training.current().circle.followers)
          if (inner_circle::isRecruit(slot)) ++heads;
      }
      String lines = String("Tribe of ") + heads + "  /  Leader " + petLabel + "\n";
      for (int i = 0; i < slots; ++i) {
        auto id = game.scouts[i];
        if (!legacy() && !activation.training.presentFollower(i)) continue;
        if (!legacy()) {
          auto role=activation.training.followerRole(i);
          id=role==inner_circle::Archetype::Unchosen ? baseGoblin : scoutArt(i);
        }
        if (id && !(id & lost))
          lines += String(i + 1) + " " + (id==baseGoblin ? "Base Goblin" : classes[id - 40]) + " - " + bosses[i].name;
        if (id && !(id & lost)) {
          if (training.role[i]) lines += String(" / ") + roleNames[training.role[i]-1] + " " + training.left[i] + "s";
          lines += "\n";
        }
      }
      strlcpy(p.lines, lines.c_str(), sizeof(p.lines));
      p.options[p.count++] = Option{"back", "Back"};
      if (legacy() && nextBase(-1)>=0) p.options[p.count++] = Option{"trainbase", "Train goblin"};
      #ifndef KING_GAME_146
      if (multiplayer::enabled && legacy()) p.options[p.count++] = Option{"near","Nearby"};
#endif
      if (canActivate()) p.options[p.count++] = Option{"chief","Chief"};
      return;
    }
    if(warning()){
      p.options[p.count++]=Option{"danger","DANGER"};
      p.options[p.count++]=Option{"tribe","Tribe"};
      return;
    }
    if (merchant.open) {
      p.options[p.count++] = Option{"buy", "Buy goblin - 100 gold"};
      p.options[p.count++] = Option{"close", "Leave"};
      return;
    }
    int i = game.next();
    String lines = String("Tribe of ") + game.party() + "  /  " + (game.party()-1) + " rescued\n";
    if (i >= 0) {
      lines += String("Floor ") + (1 + i/5) + " - " + bosses[i].name + "\n";
      auto &go = p.options[p.count++];
      go = Option{"go", "Dungeon"};
      snprintf(go.label,sizeof go.label,"Dungeon | %u gold",unsigned(game.gold));
    } else lines += "All scouts rescued!\n";
    lines += String(message) + "\n";
    strlcpy(p.lines, lines.c_str(), sizeof(p.lines));
    if (merchant.present) p.options[p.count++] = Option{"shop","Evil merchant"};
    auto &tribeButton = p.options[p.count++];
    tribeButton = Option{"tribe", "Tribe"};
    if (i<0) snprintf(tribeButton.label,sizeof tribeButton.label,"Tribe | %u gold",unsigned(game.gold));
    // Keep the existing dungeon and roster entry. If the merchant is present,
    // the Tribe screen still exposes the Chief entry without a fourth button.
    if (canActivate() && !merchant.present) p.options[p.count++] = Option{"chief","Chief"};
    return;
  }
  const auto &boss = bosses[game.target];
  auto &card = p.card;
  p.onExpedition = true;
  card.party = game.party();
  card.returning = game.phase == Return;
  if (!card.returning) p.options[p.count++] = Option{"leave", "Retreat"};
  const char *phase = card.returning ? "Returning" : game.phase == Battle ? "Boss" : "Journey";
  snprintf(p.lines, sizeof(p.lines), "%s - %u:%02u\nFloor %d - %s\n",
           phase, seconds/60, seconds%60, 1 + game.target/5,
           packs::names[game.target][0]?packs::names[game.target]:boss.name);
  if (game.phase == Battle) {
    card.encounter=game.target+1;
    strcpy(card.room, boss.room);
    strcpy(card.enemy, boss.enemy);
    card.progress = 100;
  } else {
    snprintf(card.room, sizeof(card.room), "floor-%u", boss.artFloor);
    unsigned progress = distancePct();
    card.progress = progress;
    if (!card.returning)
      strcpy(card.enemy, progress >= 18 && progress < 29 ? "Hellbat" :
             progress >= 46 && progress < 57 ? "Hellhound" :
             progress >= 74 && progress < 85 ? "Lava Slime" : "");
  }
}

void tick() {
  static Snapshot result{};
  Command cmd{};
  bool received = xQueueReceive(commands, &cmd, 0) == pdTRUE;
  const bool validCommand = received && cmd.seat == campSeat && cmd.revision == game.revision;
  uint64_t mono = monoSeconds();
  trustedUtc = trainingClock.sample(mono, uint64_t(time(nullptr)), syncedTime.load());
  if (!blocked && openingChief && (trustedUtc || mono >= 15)) {
    // If synchronization is unavailable, credit only this boot's monotonic
    // elapsed. Never invent powered-off time or wait forever for Wi-Fi.
    openChief(false, trustedUtc ? mono : 0, trustedUtc);
  }
  if (!blocked && legacy()) {
    recoverActivityTime(); updateDanger();
    if (!migrateIfReady()) blocked=true;
    if (!blocked) serviceTraining();
  }
  if (chiefScreen && legacy() && !canActivate()) {
    chiefScreen = false; lastSecond = UINT32_MAX;
  }
  checkpointTraining();
#if defined(WAVESHARE_LCD_2) && !defined(KING_146)
  rivalUiTick();
#endif
  if (circleMenu==CircleMenu::BattleView && !combatView()) circleMenu=CircleMenu::Manage;
  if (circleMenu==CircleMenu::TribalView && !tribalView()) circleMenu=CircleMenu::Manage;
  mono = monoSeconds();
  if (!blocked && !openingChief && validCommand) {
#ifdef KING_GAME_146
    if (activation.training.rescueActive()) {
      if (!strcmp(cmd.action,"rescuefree"))
        handleOutcome(activation.training.freeRescue(mono),mono);
    } else if (!strcmp(cmd.action,"rescueopen") && !legacy() && !chiefScreen && !roster) {
      handleOutcome(activation.training.startRescue(mono,trustedUtc),mono);
    } else
#endif
    if (worldView()) {
      if (!strcmp(cmd.action,"worldack"))
        handleOutcome(activation.training.acknowledgeEncounter(mono,trustedUtc),mono);
    } else if (chiefScreen && !legacy() && circleMenu!=CircleMenu::None) {
      circleCommand(cmd.action,mono);
    } else if (!strcmp(cmd.action,"worldopen") && !legacy() && !roster && !nearby::visible) {
      chiefScreen=true; circleFromCamp=true; circleDirect=false; circleMenu=CircleMenu::World;
      roster=false; combatMenu=CombatMenu::None;
    } else if (!strcmp(cmd.action,"circleopen") && !legacy() && !roster && !nearby::visible) {
      chiefScreen=true; circleFromCamp=true; circleDirect=false; circleMenu=CircleMenu::Root;
      roster=false; combatMenu=CombatMenu::None;
    } else if (!legacy() && !chiefScreen && strlen(cmd.action)==7 &&
               !strncmp(cmd.action,"icopen",6) && cmd.action[6]>='0' && cmd.action[6]<='3') {
      openLeader(unsigned(cmd.action[6]-'0'));
    } else if (!strcmp(cmd.action, "chief") && (!legacy() || canActivate()) && !nearby::visible) {
      chiefScreen = true; roster = false; combatMenu = CombatMenu::None;
    } else if (chiefScreen && !strcmp(cmd.action, "chiefback")) {
      chiefScreen = false; combatMenu = CombatMenu::None;
    } else if (chiefScreen && !strcmp(cmd.action, "fightback")) combatMenu = CombatMenu::None;
    else if (chiefScreen && !legacy() && combatMenu==CombatMenu::None &&
             !strcmp(cmd.action,"circle")) circleMenu=CircleMenu::Root;
    else if (chiefScreen && !strcmp(cmd.action, "activate") && canActivate()) openChief(true, mono, trustedUtc);
    else if (chiefScreen && !legacy() && !activation.training.leaderBusy(0) &&
             combatMenu == CombatMenu::None &&
             (!strcmp(cmd.action, "duel") || (!strcmp(cmd.action, "war") && activation.training.groupCount(0)))) {
      combatMenu = !strcmp(cmd.action, "duel") ? CombatMenu::Duel : CombatMenu::War;
    } else if (chiefScreen && !legacy() && !activation.training.leaderBusy(0) && combatMenu != CombatMenu::None) {
      unsigned skulls = !strcmp(cmd.action, "easy") ? 1 : !strcmp(cmd.action, "hard") ? 2 :
                        !strcmp(cmd.action, "deadly") ? 3 : 0;
      if (skulls) {
        // Draw once at start; the snapshot is durable before the first frame.
        auto outcome = activation.training.startCombat(combatMenu == CombatMenu::War, skulls,
                            1 + esp_random() % 6, true, mono, trustedUtc);
        if (outcome != chieftain::Outcome::Rejected) combatMenu = CombatMenu::None;
        handleOutcome(outcome, mono);
      }
    } else if (chiefScreen && !legacy() && !activation.training.leaderBusy(0) &&
             (!strcmp(cmd.action, "train") || !strcmp(cmd.action, "mentor"))) {
      const bool mentoring = !strcmp(cmd.action, "mentor");
      trainingMessage = "Ready to train";
      handleOutcome(activation.training.start(
        circleDuration(0,mentoring), true, mono, trustedUtc,
        mentoring ? chieftain::Activity::Mentoring : chieftain::Activity::Training), mono);
    } else if (chiefScreen && !legacy() && activation.training.leaderBusy(0) && !activation.training.current().combatBusy() &&
               !strcmp(cmd.action, "stoptrain")) {
      trainingMessage = "Ready to train";
      handleOutcome(activation.training.cancel(0,mono,trustedUtc), mono);
    } else if (!legacy() && !chiefScreen && !strcmp(cmd.action, "tribe")) roster = true;
    else if (!legacy() && !chiefScreen && !strcmp(cmd.action, "back")) roster = false;
  }
  if (blocked || !legacy() || chiefScreen || occupied() || warning() || roster || game.phase != Home) {
    if (merchant.open || merchant.present) lastSecond = UINT32_MAX;
    merchant.open = merchant.present = false;
  }
  bool due = !blocked && legacy() && game.phase != Home && millis()-started >= game.duration();
  if (!blocked && legacy() && !chiefScreen && (received || due)) {
    Save candidate = game;
    bool changed = false;
    if (due) {
      changed = candidate.advance(false, esp_random());
      if (game.phase == Battle) winnings = candidate.gold - game.gold;
      message = "Scout rescued!";
    } else if (validCommand) {
      if (roster && !occupied() && !warning() && game.phase==Home) {
        if (!strcmp(cmd.action,"trainbase")) trainingSlot=nextBase(-1);
        if (!strcmp(cmd.action,"trainnext") && trainingSlot>=0) trainingSlot=nextBase(trainingSlot);
        if (!strcmp(cmd.action,"trainback")) trainingSlot=-1;
        if (strlen(cmd.action)==5 && !strncmp(cmd.action,"role",4) &&
            cmd.action[4]>='0' && cmd.action[4]<='3' && trainingSlot>=0) {
          Training candidate=training;
          if (candidate.start(game,trainingSlot,cmd.action[4]-'0',trainingUtc())) {
            if (!saveTraining(candidate)) blocked=true;
            else { trainingSlot=-1; lastSecond=UINT32_MAX; }
          }
        }
      }
      if (!strcmp(cmd.action,"shop") && merchant.present) merchant.open = true;
      if (!strcmp(cmd.action,"close")) merchant.open = false;
      if (!strcmp(cmd.action,"buy") && !warning() && !occupied()) changed = merchant.buy(candidate,esp_random());
      if (multiplayer::enabled && roster && game.phase==Home) nearby::action(cmd.action,storage);
      if(!strcmp(cmd.action,"danger") && warning() && !roster){
        auto next=event;
        next.start(game,esp_random);
        saveEvent(next);
      }
      if(!strcmp(cmd.action,"rescue") && event.phase==danger::Missing){
        auto next=event;
        next.phase=danger::Rescue;
        remaining=danger::rescueSeconds;
        time_t utc=time(nullptr);
        if(utc>1700000000) next.deadline=utc+remaining;
        saveEvent(next);
      }
      if (!strcmp(cmd.action, "go") && !roster && !merchant.open && !nearby::visible && !occupied() && !warning()) changed = candidate.depart(esp_random());
      if (!strcmp(cmd.action, "leave")) {
        changed = candidate.advance(true);
        message = game.party() > 1 ? "Retreated. One scout lost." : "Retreated.";
      }
      if (!strcmp(cmd.action, "tribe")) roster = true;
      if (!strcmp(cmd.action, "back")) { roster = false; trainingSlot=-1; }
    }
    if (changed && !commit(candidate)) blocked = true;
  }
  checkpointLegacyActivity();
  unsigned seconds = blocked || game.phase == Home ? 0 :
      (game.duration() - min(game.duration(), uint32_t(millis()-started)) + 999)/1000;
  if(legacy() && event.phase==danger::Rescue) seconds=remaining;
  if(trainingBusy()) {
    seconds=UINT32_MAX;
    for (unsigned leader=0;leader<4;++leader)
      if (activation.training.leaderActivity(leader)!=chieftain::Activity::Idle)
        seconds=min(seconds,leaderLeft(leader));
  }
  if (worldView()) seconds=activation.training.sceneLeftAt(mono);
#ifdef KING_GAME_146
  if (activation.training.rescueActive()) seconds=activation.training.rescueAt(mono).remaining;
#endif
  if (wifi.getConfigPortalActive() && nearby::visible) {
    nearby::visible=false;
    lastSecond=UINT32_MAX;
  }
  if (wifi.getConfigPortalActive()) radio_transport::stop();
  if (multiplayer::enabled && !wifi.getConfigPortalActive() && legacy() && nearby::service(storage)) lastSecond=UINT32_MAX;
  if (!received && !due && seconds == lastSecond) return;
  lastSecond = seconds;
  if (received && cmd.action[0]) ++result.completed;
  result.status = Status::Online;
  memset(&result.player, 0, sizeof(Player));
  describe(result.player, seconds);
  xQueueOverwrite(updates, &result);
}
} // namespace localCamp
