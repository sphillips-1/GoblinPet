#pragma once
// LCD interaction for authenticated rivals. Included after the runtime bridge.
// All save and live-session operations run on the game loop.
namespace localCamp {
enum class RivalPage { List, Mode, Legend, Session };
RivalPage rivalPage=RivalPage::List;
uint64_t rivalSelected=0, rivalUiPeers[2]={}, rivalOwnedRally=0;
bool rivalUiStarted=false;
uint64_t rivalRandomId() {
  uint64_t id;
  do { id=(uint64_t(esp_random())<<32)|esp_random(); } while (!id);
  return id;
}
uint8_t rivalDie() {
  uint32_t n;
  do { n=esp_random(); } while (n>=UINT32_MAX-3u);
  return uint8_t(1+n%6);
}
uint16_t rivalPower() {
  unsigned power=0;
  for (unsigned l=0;l<4;++l) power+=warband::project(activation.training,l).power;
  return uint16_t(power);
}
bool rivalSaved(chieftain::Outcome result,uint64_t mono) {
  handleOutcome(result,mono);
  return result==chieftain::Outcome::Saved || result==chieftain::Outcome::Unchanged ||
         result==chieftain::Outcome::Completed;
}
void rivalUiOpen() {
  if (!multiplayer::enabled) return;
  const auto status=rival_runtime::live().view().status;
  rivalPage=status==rival_live::Status::Idle ? RivalPage::List : RivalPage::Session;
  rivalSelected=0; lastSecond=UINT32_MAX;
}
void rivalUiTick() {
  auto &training=activation.training;
  if (!training.ready()) return;
  auto &live=rival_runtime::live();
  uint64_t mono=monoSeconds();
  if (!rivalUiStarted) {
    rivalUiStarted=true;
    // A competition has no durable reward. Release an orphaned lock after
    // restart. Cooperative journals remain owned by the recovery protocol.
    if (training.rivalRallyId() && training.rivalCoop().phase==rival_coop::Phase::Idle &&
        live.view().status==rival_live::Status::Idle)
      rivalSaved(training.endRivalRally(training.rivalRallyId(),mono,trustedUtc),mono);
  }
  const auto &v=live.view();
  if (v.status==rival_live::Status::Interrupted && v.rejected &&
      v.mode==rival_live::Mode::Cooperative && training.rivalCoop().originator &&
      !training.rivalCoop().peerSerial && training.rivalCoop().localSerial==v.transaction) {
    if (rivalSaved(training.cancelCoopOffer(training.rivalRallyId(),mono,trustedUtc),mono)) {
      rivalOwnedRally=0; live.dismiss(); rivalPage=RivalPage::List; lastSecond=UINT32_MAX;
    }
  }
  if (rivalOwnedRally && (v.status==rival_live::Status::Result ||
      v.status==rival_live::Status::Interrupted) &&
      training.rivalCoop().phase==rival_coop::Phase::Idle) {
    if (rivalSaved(training.endRivalRally(rivalOwnedRally,mono,trustedUtc),mono)) rivalOwnedRally=0;
  }
  if (v.status==rival_live::Status::Result &&
      training.rivalCoop().phase==rival_coop::Phase::Complete &&
      training.rivalCoop().acknowledged && training.rivalRallyId()) {
    rivalSaved(training.endRivalRally(training.rivalRallyId(),mono,trustedUtc),mono);
  }
  if (multiplayer::enabled && v.status==rival_live::Status::Incoming && !chiefScreen && !roster &&
      !nearby::visible && !worldView() && !blocked && !openingChief) {
    chiefScreen=true; circleMenu=CircleMenu::Rivals; circleFromCamp=true; circleDirect=false;
    rivalPage=RivalPage::Session; lastSecond=UINT32_MAX;
  }
  // The normal camp redraw clock can be stationary while a peer changes.
  static uint64_t signature=0;
  uint64_t sig=uint64_t(v.status) ^ v.peer ^ v.transaction ^
    (uint64_t(training.rivalCoop().phase)<<48) ^ training.rivalRallyId();
  rival_runtime::Remote peer;
  for (unsigned i=0;i<2;++i)
    if (rival_runtime::instance().peerAt(i,millis(),peer)) sig ^= (peer.id << (i+1)) | (peer.id >> (63-i));
  if (sig!=signature) { signature=sig; if (circleMenu==CircleMenu::Rivals) lastSecond=UINT32_MAX; }
}
void rivalUiDescribe(Player &p) {
  using S=rival_live::Status;
  const auto &v=rival_runtime::live().view();
  const auto &training=activation.training;
  auto add=[&](const char *action,const char *label) {
    auto &o=p.options[p.count++]; strlcpy(o.action,action,sizeof o.action); strlcpy(o.label,label,sizeof o.label);
  };
  const char *title="RIVAL TRIBES", *line="CHOOSE A TRIBE", *hint="SAME WI-FI CHANNEL";
  char detail[40], help[48];
  if (v.status!=S::Idle && rivalPage!=RivalPage::Session) rivalPage=RivalPage::Session;
  if (rivalPage==RivalPage::List) {
    rival_runtime::Remote peer;
    for (unsigned i=0;i<2;++i) {
      rivalUiPeers[i]=0;
      if (!rival_runtime::instance().peerAt(i,millis(),peer)) continue;
      rivalUiPeers[i]=peer.id;
      char label[32]; snprintf(label,sizeof label,"TRIBE %04X",unsigned(peer.id & 0xffff));
      add(i ? "rvpeer1" : "rvpeer0",label);
    }
    if (!p.count) { line="NO RIVALS NEARBY"; hint="CHECK WI-FI"; }
  } else if (rivalPage==RivalPage::Mode) {
    snprintf(detail,sizeof detail,"TRIBE %04X",unsigned(rivalSelected & 0xffff)); line=detail;
    hint=training.rivalRallyReady() ? "CHOOSE A CHALLENGE" : "WAIT FOR ACTIVITIES";
    if (training.rivalRallyReady()) {
      add("rvfriendly","FRIENDLY"); add("rvtribal","TRIBAL");
      if (training.legendRecords().unlocked) add("rvcoop","COOPERATIVE");
    }
  } else if (rivalPage==RivalPage::Legend) {
    line="CHOOSE A LEGEND"; hint="COOPERATIVE";
    const char *names[]={"ASH WYRM","IRON COLOSSUS","MOON STAG"};
    const char *actions[]={"rvlegend1","rvlegend2","rvlegend3"};
    for (unsigned i=0;i<3;++i)
      if (training.legendRecords().unlocked & living_legendary::catalog(i).bit) add(actions[i],names[i]);
  } else {
    snprintf(detail,sizeof detail,"TRIBE %04X",unsigned(v.peer & 0xffff)); line=detail;
    const char *mode=v.mode==rival_live::Mode::Friendly ? "FRIENDLY" :
      v.mode==rival_live::Mode::Tribal ? "TRIBAL" : "COOPERATIVE";
    snprintf(help,sizeof help,"%s",mode); hint=help;
    if (v.status==S::Incoming) {
      line="INCOMING INVITE";
      if (training.rivalRallyReady()) add("rvaccept","ACCEPT");
      add("rvdecline","DECLINE");
    } else if (v.status==S::Outgoing) {
      line="WAITING FOR REPLY";
      if (v.mode!=rival_live::Mode::Cooperative) add("rvcancel","CANCEL");
    } else if (v.status==S::Active) line="CONNECTING";
    else if (v.status==S::Interrupted) {
      line=training.rivalCoop().phase!=rival_coop::Phase::Idle ? "RECONNECTING" : "CONNECTION LOST";
      if (training.rivalCoop().phase==rival_coop::Phase::Idle) add("rvdone","DONE");
    } else if (v.status==S::Result) {
      if (v.mode==rival_live::Mode::Cooperative) {
        const auto &c=training.rivalCoop();
        if (c.phase==rival_coop::Phase::Fighting) line="CO-OP FIGHTING";
        else if (c.phase==rival_coop::Phase::Recovering) line="WAR BANDS RESTING";
        else if (c.phase==rival_coop::Phase::Complete) {
          line=rival_coop::won(c) ? "CO-OP VICTORY" : "CO-OP RETREAT";
          if (!training.rivalRallyId()) add("rvdone","DONE");
        } else { line="CO-OP COMPLETE"; add("rvdone","DONE"); }
      } else {
        using O=rival_challenge::Outcome;
        line=v.outcome==O::Draw ? "DRAW" :
          ((v.outcome==O::First)==v.initiator) ? "VICTORY" : "DEFEAT";
        add("rvdone","DONE");
      }
    }
  }
  snprintf(p.lines,sizeof p.lines,"%s\n%s\n%s",title,line,hint);
  add("rvback","BACK");
}
void rivalUiCommand(const char *action,uint64_t mono) {
  if (!multiplayer::enabled) return;
  using M=rival_live::Mode; using S=rival_live::Status;
  auto &training=activation.training;
  auto &live=rival_runtime::live();
  const auto v=live.view();
  if (!strcmp(action,"rvback")) {
    if (rivalPage==RivalPage::Session && v.status!=S::Idle) return;
    if (rivalPage==RivalPage::Legend) rivalPage=RivalPage::Mode;
    else if (rivalPage!=RivalPage::List) rivalPage=RivalPage::List;
    else { circleMenu=CircleMenu::World; return; }
  } else if (rivalPage==RivalPage::List && (!strcmp(action,"rvpeer0") || !strcmp(action,"rvpeer1"))) {
    unsigned i=action[6]-'0';
    rival_snapshot::Snapshot snapshot;
    if (i<2 && rivalUiPeers[i] && rival_runtime::instance().snapshot(rivalUiPeers[i],millis(),snapshot)) {
      rivalSelected=rivalUiPeers[i]; rivalPage=RivalPage::Mode;
    }
  } else if (rivalPage==RivalPage::Mode && !strcmp(action,"rvcoop")) rivalPage=RivalPage::Legend;
  else if ((rivalPage==RivalPage::Mode && (!strcmp(action,"rvfriendly") || !strcmp(action,"rvtribal"))) ||
           (rivalPage==RivalPage::Legend && strlen(action)==9 && !strncmp(action,"rvlegend",8) &&
            action[8]>='1' && action[8]<='3')) {
    rival_snapshot::Snapshot snapshot;
    if (!training.rivalRallyReady() || !rivalSelected ||
        !rival_runtime::instance().snapshot(rivalSelected,millis(),snapshot) || v.status!=S::Idle) return;
    // Bring local work up to date before freezing the published contribution.
    auto checkpoint=training.checkpoint(mono,trustedUtc,false,true);
    if (checkpoint==chieftain::Outcome::StorageError) { handleOutcome(checkpoint,mono); return; }
    uint64_t lock=rivalRandomId(), transaction=lock;
    uint8_t die=rivalDie(), legend=0;
    M mode=!strcmp(action,"rvfriendly") ? M::Friendly : M::Tribal;
    if (rivalPage==RivalPage::Legend) {
      mode=M::Cooperative; legend=uint8_t(action[8]-'0');
      if (training.rivalCoop().counter==UINT64_MAX) return;
      transaction=training.rivalCoop().counter+1;
      if (!rivalSaved(training.prepareCoopOffer(lock,rivalSelected,rival_runtime::legendEnemy(legend),
                       rivalPower(),die,mono,trustedUtc),mono)) return;
    } else if (!rivalSaved(training.beginRivalRally(lock,mono,trustedUtc),mono)) return;
    if (!live.invite(rivalSelected,mode,transaction,rivalPower(),die,millis(),legend)) {
      if (mode==M::Cooperative) rivalSaved(training.cancelCoopOffer(lock,mono,trustedUtc),mono);
      else rivalSaved(training.endRivalRally(lock,mono,trustedUtc),mono);
      return;
    }
    rivalOwnedRally=lock; rivalPage=RivalPage::Session;
  } else if (rivalPage==RivalPage::Session) {
    if (!strcmp(action,"rvdecline") && v.status==S::Incoming) live.respond(false,0,0,millis());
    else if (!strcmp(action,"rvaccept") && v.status==S::Incoming && training.rivalRallyReady()) {
      auto cp=training.checkpoint(mono,trustedUtc,false,true);
      if (cp==chieftain::Outcome::StorageError) { handleOutcome(cp,mono); return; }
      uint64_t lock=rivalRandomId(), serial=0;
      uint8_t die=rivalDie();
      if (v.mode==M::Cooperative) {
        if (training.rivalCoop().counter==UINT64_MAX) return;
        serial=training.rivalCoop().counter+1;
        if (!rivalSaved(training.prepareCoopAccept(lock,v.peer,v.transaction,rival_runtime::legendEnemy(v.legend),
            uint16_t(v.firstPower),v.firstDie,true,rivalPower(),die,mono,trustedUtc),mono)) return;
      } else if (!rivalSaved(training.beginRivalRally(lock,mono,trustedUtc),mono)) return;
      if (!live.respond(true,rivalPower(),die,millis(),serial)) {
        if (v.mode!=M::Cooperative) rivalSaved(training.endRivalRally(lock,mono,trustedUtc),mono);
        else rivalSaved(training.rejectCoop(lock,v.peer,serial,v.transaction,mono,trustedUtc),mono);
        return;
      }
      rivalOwnedRally=lock;
    } else if (!strcmp(action,"rvcancel") && v.status==S::Outgoing) live.cancel(millis());
    else if (!strcmp(action,"rvdone") && (v.status==S::Result || v.status==S::Interrupted)) {
      if (training.rivalRallyId()) return;
      live.dismiss(); rivalPage=RivalPage::List;
    }
  }
  lastSecond=UINT32_MAX;
}
} // namespace localCamp
