#pragma once
// Shared native-resolution activated Chief surface. Draw and touch use the
// same rectangles; no hidden numerical stats, equipment management or claims.
#include "chieftain_combat_scene.h"
#include "chieftain_training.h"

namespace chiefPanel {
struct Rect {
  int x,y,w,h;
  bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
};
inline Rect action(int index,int count) {
  if(index==count-1) return {4,3,72,34}; // Back
  if(count==6 && index==4) return {240,3,76,34}; // Inner Circle
  if(count==4 && index==2) return {240,3,76,34};
  if(count==6) return {4+(index%2)*160,153+(index/2)*43,152,40};
  if(count==4) return {4+index*160,196,152,40};
  if(count==5) return {4+(index%2)*160,153+(index/2)*43,152,40};
  if(count==3) return {4+index*160,196,152,40};
  return {84,196,152,40}; // Cancel
}
inline int hit(int x,int y,int count) {
  for(int i=0;i<count;++i) if(action(i,count).contains(x,y)) return i;
  return -1;
}
using chiefScene::rect;
using chiefScene::span;
using chiefScene::text;
constexpr uint16_t background=0x0842, border=0x6b6d, card=0x1928, white=0xffdf;
inline void button(uint16_t *row,int y,Rect r,const char *label) {
  rect(row,y,r.x,r.y,r.w,r.h,border);
  rect(row,y,r.x+1,r.y+1,r.w-2,r.h-2,0x2149);
  text(row,y,r.x+r.w/2,r.y+(r.h-14)/2,label,white,2);
}
inline void bar(uint16_t *row,int y,int x,int top,int w,unsigned pct,uint16_t color) {
  rect(row,y,x,top,w,10,border);
  rect(row,y,x+1,top+1,w-2,8,background);
  rect(row,y,x+2,top+2,(w-4)*pct/100,6,color);
}
inline void growth(uint16_t *row,int y,int center,int top,const chieftain::Growth &g) {
  constexpr uint16_t colors[]={0xcc66,0xce79,0xff40,0x9eff,0xf9df};
  constexpr uint8_t star[9]={0x08,0x08,0x1c,0x7f,0x3e,0x1c,0x3e,0x36,0x22};
  if(y>=top && y<top+18) {
    for(int i=0;i<5;++i) for(int j=0;j<7;++j)
      if(star[(y-top)/2] & (1<<(6-j)))
        span(row,center-7+(i-2)*22+j*2,2,i<g.stars?colors[g.tier]:0x6b6d);
  }
  bar(row,y,center-55,top+20,110,g.progress,colors[g.tier]);
}
struct Frame {
  bool cat, active, recovering, mentoring, victory, defeat, practiced;
  bool followers;
  unsigned left, pct, count;
  chieftain::Equipment gear;
  chieftain::Growth leader, cohort;
  Frame(bool cat_,const chieftain::State &s,unsigned present,unsigned remaining,unsigned progress,bool completedPractice=false)
    : cat(cat_),active(s.busy()),recovering(s.recovering()),mentoring(s.mentoringBusy()),
      victory(s.lastResult==chieftain::CombatResult::DuelWon || s.lastResult==chieftain::CombatResult::WarWon),
      defeat(s.lastResult==chieftain::CombatResult::DuelLost || s.lastResult==chieftain::CombatResult::WarLost),
      practiced(completedPractice),followers(present!=0),left(remaining),pct(progress),count(present),
      gear(chieftain::equipment(s.leaderPractice())),leader(chieftain::growth(s.leaderPractice())),
      cohort(chieftain::growth(s.cohortPractice())) {}
  int actions() const { return active ? (recovering?1:2) : followers?6:4; }
  const char *label(int index) const {
    if(index==actions()-1) return "BACK";
    if(active) return "CANCEL";
    if(index==actions()-2) return "CIRCLE";
    if(!followers) return index==0?"TRAIN":"DUEL";
    constexpr const char *labels[]={"TRAIN","MENTOR","DUEL","BATTLE"};
    return labels[index];
  }
};
inline void paint(uint16_t *row,int y,const Frame &f,const chiefVisual::Sprite &sprite) {
  for(int x=0;x<320;++x) row[x]=background;
  text(row,y,198,11,f.cat?"IRIWICK":"PIPMERE",chiefScene::gold,2);
  rect(row,y,4,40,140,108,card);
  rect(row,y,150,40,166,108,card);
  if(y>=40 && y<105) sprite.paint(row,y,4,144);
  text(row,y,74,105,chieftain::equipmentName(f.gear),chiefScene::gold);
  growth(row,y,74,116,f.leader);
  if(f.followers) {
    char population[24]; snprintf(population,sizeof population,"FOLLOWERS %u",f.count);
    text(row,y,233,46,population,white);
    growth(row,y,233,58,f.cohort);
  } else text(row,y,233,57,"NO FOLLOWERS YET",white);
  if(f.active) {
    text(row,y,233,95,f.recovering?"RESTING":f.mentoring?"MENTORING":"TRAINING",chiefScene::gold,2);
    char timer[20]; snprintf(timer,sizeof timer,"%u:%02u",f.left/60,f.left%60);
    text(row,y,233,114,timer,white,2);
    bar(row,y,164,133,138,f.pct,0x6e67);
    text(row,y,160,168,f.recovering?"REST TO FIGHT AGAIN":"BACK KEEPS PRACTICE GOING",white);
  } else {
    text(row,y,233,96,f.victory?"VICTORY":f.defeat?"SAFE AT CAMP":f.practiced?"GREAT WORK":"READY",chiefScene::gold,2);
    text(row,y,233,119,f.victory||f.defeat||f.practiced?"GROWTH EARNED":"TRAIN OR FIGHT",white);
  }
  for(int i=0;i<f.actions();++i) button(row,y,action(i,f.actions()),f.label(i));
}
inline void campFooter(uint16_t *row,int y,chieftain::Activity activity) {
  for(int x=0;x<320;++x) row[x]=background;
  const char *label="CHIEF";
  switch(activity) {
    case chieftain::Activity::Training: label="TRAINING"; break;
    case chieftain::Activity::Mentoring: label="MENTORING"; break;
    case chieftain::Activity::Duel: label="DUELING"; break;
    case chieftain::Activity::Warleading: label="BATTLE"; break;
    case chieftain::Activity::DuelRecovery:
    case chieftain::Activity::WarRecovery: label="RESTING"; break;
    default: break;
  }
  button(row,y,{4,196,152,40},label);
  button(row,y,{164,196,152,40},"TRIBE");
}
} // namespace chiefPanel
