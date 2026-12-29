#pragma once
// Shared 320x240 tribal battle view. Include after dungeon_scouts.h.
#include "chieftain_combat_scene.h"
#include "tribal_combat.h"

namespace tribalScene {
struct Art {
  const uint16_t *chief=nullptr;
  int width=0,height=0,idleHeight=0,idleFeet=0,center=0;
  chieftain::Equipment equipment=chieftain::Equipment::Original;
  const uint16_t *leaders[4]={}; // Existing 36x38 class frames.
};
struct Actor {
  int x,feet,height,kind,leader;
};
inline int wave(uint32_t tick,unsigned period) {
  unsigned n=tick%period;
  return int(n<period/2 ? n : period-n);
}
// Sort by feet so the closer sprites cover distant ones consistently.
struct Frame {
  tribal_combat::Snapshot fight{};
  unsigned progress=0,left=0;
  uint32_t ms=0;
  unsigned population[4]={};
  unsigned actors(Actor (&out)[11]) const {
    unsigned n=0;
    const uint32_t tick=ms/100;
    for (unsigned i=0;i<4;++i) {
      if (!population[i]) continue;
      const int base=24+int(i)*48;
      const int feet=76+int(i)*25+wave(tick+i*7,19)/2;
      out[n++]={base+wave(tick+i*9,27)*2,feet,i ? 40 : 46,0,int(i)};
      if (population[i]>1)
        out[n++]={base+19+wave(tick+i*11,23)*2,feet+4,31,1,int(i)};
    }
    out[n++]={262+wave(tick,19),100+wave(tick+3,17)/2,0,2,0};
    out[n++]={280-wave(tick+7,21),150+wave(tick+5,15)/2,0,2,0};
    if (fight.skulls>=2) out[n++]={291-wave(tick+9,23),177+wave(tick,17)/2,0,2,0};
    for (unsigned i=1;i<n;++i) {
      Actor a=out[i]; unsigned j=i;
      while (j && out[j-1].feet>a.feet) {out[j]=out[j-1]; --j;}
      out[j]=a;
    }
    return n;
  }
  void paint(uint16_t *row,int y,const Art &art) const {
    if (!row || y<0 || y>=240) return;
    using namespace chiefScene;
    if (y>=arenaTop && y<arenaBottom) {
      const int worldY=y-arenaTop+10;
      for (int x=0;x<320;++x) {
        const int tile=(x+((y/16)&1)*12)/24;
        const bool seam=y%16==0 || (x+((y/16)&1)*12)%24==0;
        row[x]=y<76 ? (seam?0x20c5:0x2947) : seam?0x20c5:((tile+y/16)%3?0x3188:0x39c9);
        if (y<56 && (x%80<6 || x%80>73)) row[x]=0x1083;
      }
      Actor list[11]; unsigned n=actors(list);
      for (unsigned i=0;i<n;++i) {
        const Actor &a=list[i];
        if (a.kind==2) { monster(row,worldY,a.x,a.feet,2,int(ms/100%5),fight.skulls); continue; }
        if (a.leader==0 && a.kind==0) {
          chiefVisual::Sprite sprite(art.chief,art.width,art.height,art.idleHeight,art.idleFeet,
            art.center,a.x,a.feet,a.height,art.equipment);
          sprite.paint(row,worldY);
        } else scoutLeader(row,worldY,art.leaders[a.leader],a.x,a.feet,a.height);
      }
      return;
    }
    for (int x=0;x<320;++x) row[x]=panelColor;
    if (y<arenaTop) {
      text(row,y,68,4,"YOUR TRIBE",white,1); text(row,y,252,4,"ENEMIES",white,2);
      unsigned pct=progress>100?100:progress;
      unsigned hp=fight.won()?100-pct:100;
      unsigned foe=fight.won()?100:100-pct;
      healthBar(row,y,8,hp,0x56ab); healthBar(row,y,192,foe,0xe2c8);
      for (unsigned i=0;i<fight.skulls && i<3;++i) skull(row,y,145+int(i)*10,3,1,gold);
      die(row,y,fight.die);
    } else {
      char timer[16]; snprintf(timer,sizeof timer,"%u:%02u",left/60,left%60);
      text(row,y,44,211,"TRIBAL",gold,1); text(row,y,44,222,timer,white,1);
      rect(row,y,84,198,152,38,0x6b6d); rect(row,y,85,199,150,36,0x2149);
      text(row,y,160,209,"BACK",white,2); text(row,y,274,212,"AUTO",white,1);
    }
  }
};
} // namespace tribalScene
