#pragma once
// Included after dungeon_scouts.h. Same scanline renderer on the LCD and in
// native-resolution host previews. The sprite data is supplied by the existing
// art cache; the enemy and arena are original, compact pixel primitives.
#include "chieftain_combat.h"
#include "chieftain_sprite.h"
#include "inner_circle_archetypes.h"
#include "pixel_ui.h"
#include "warband_combat_scene.h"

namespace chiefScene {
constexpr int width = 320, height = 240, arenaTop = 36, arenaBottom = 196;
constexpr uint16_t ink = 0x10a3, panelColor = 0x1928, gold = 0xff45, white = 0xffdf;
using pixelUi::span;
using pixelUi::rect;
using pixelUi::text;
using pixelUi::glyph;
inline void skull(uint16_t *row, int y, int x, int top, int scale, uint16_t color) {
  int sy = y - top;
  if (sy < 0 || sy >= 8 * scale) return;
  constexpr uint8_t mask[8] = {0x3c,0x7e,0xff,0xdb,0xdb,0x7e,0x3c,0x24};
  for (int i=0; i<8; ++i)
    if (mask[sy/scale] & (0x80 >> i)) span(row,x+i*scale,scale,color);
}
inline void healthBar(uint16_t *row,int y,int x,unsigned pct,uint16_t color) {
  rect(row,y,x,22,120,10,0x7bef);
  rect(row,y,x+1,23,118,8,ink);
  rect(row,y,x+2,24,int(116*pct/100),6,color);
}
inline void die(uint16_t *row,int y,uint8_t roll) {
  rect(row,y,151,15,18,18,gold);
  rect(row,y,153,17,14,14,white);
  constexpr int dots[7][2]={{156,20},{164,20},{156,24},{160,24},{164,24},{156,28},{164,28}};
  constexpr uint8_t masks[]={0,8,65,73,99,107,119};
  if (roll>6) return;
  for (int i=0;i<7;++i) if (masks[roll] & (1<<i))
    rect(row,y,dots[i][0]-1,dots[i][1]-1,3,3,ink);
}
inline int wave(int tick,int period) {
  const int t=tick%period;
  return (t < period/2 ? t : period-t);
}
struct Frame {
  bool group, ranged;
  int tick, chiefX, chiefFeet, foeX, foeFeet;
  unsigned progress, left;
  chieftain::Combat combat;
  inner_circle::Archetype role;
  Frame(bool group_,bool ranged_,uint32_t ms,unsigned pct,unsigned seconds,chieftain::Combat c,
        inner_circle::Archetype role_=inner_circle::Archetype::Unchosen)
    : group(group_),ranged(ranged_),tick(int(ms/100%100000)),
      chiefX((group ? 147 : ranged ? 100 : 123)+wave(tick,16)*(ranged?2:5)-wave(tick+3,23)),
      chiefFeet(147+wave(tick+5,13)/2),
      foeX((group ? 244 : 218)-wave(tick+6,19)*2),
      foeFeet(132+wave(tick,15)/2),progress(pct),left(seconds),combat(c),role(role_) {}
};
// An original armored horned foe, built from stepped pixel silhouettes.
// Enemy-side group actors share the same aggregate pool.
inline void monster(uint16_t *row,int y,int x,int feet,int scale,int pose,uint8_t skulls) {
  const int dy=feet-1-y;
  if (dy<0 || dy>=24*scale) return;
  // Read top-to-bottom, with a distinct head, eyes, armor, hands and feet.
  static constexpr char body[24][25]={
    "   H                 H  ",
    "   HH               HH  ",
    "    HH             HH   ",
    "     HHH         HHH    ",
    "      OOOOOOOOOOOOO     ",
    "      OLLLLLLLLLLLO     ",
    "      OLLDDLLLDDLLO     ",
    "      OLLYYLLLYYLLO     ",
    "      OLLLLLLLLLLLO     ",
    "       OLDDDDLLOO       ",
    "     OOOOOOOOOOOOOOO    ",
    "   OOLLLSSSSSLLLLOOOO   ",
    "  OOLLLSLLLLLSLLLLOOOO  ",
    "  OOLLSSLLRLLSSLLLOOOO  ",
    "  OOOLSSLLLLLSSLOOOOOO  ",
    "   OOLSSSSSSSSSLOOOOO   ",
    "    OOLLLLLLLLLOOOOO    ",
    "    OOOOHHHHHHOOOOO     ",
    "      OOOOOOOOOOO       ",
    "      OLLLO OLLLO       ",
    "      OLLLO OLLLO       ",
    "      OLLLO OLLLO       ",
    "     OOOOLO OLOOOO      ",
    "     OOOOOO OOOOOO      "
  };
  const int sy=23-dy/scale;
  const uint16_t shade=skulls==3?0x6052:skulls==2?0x8985:0x59c7;
  const uint16_t light=skulls==3?0xa35c:skulls==2?0xd2e8:0xa36b;
  for (int i=0;i<24;++i) {
    const char pixel=body[sy][i];
    if (pixel==' ') continue;
    const uint16_t color=pixel=='O'?ink:pixel=='L'?light:pixel=='H'?0xded2:
      pixel=='Y'?gold:pixel=='D'?0x2104:pixel=='R'?0xfda0:shade;
    span(row,x+(i-12)*scale,scale,color);
  }
  // Stagger the weapon sweep rather than moving an enemy grid.
  if (sy==12 || sy==13 || sy==14) span(row,x-12*scale-pose,10*scale,sy==13?0xded2:0x6350);
}
// A lieutenant uses their stable scout's own walk frame, scaled into the
// foreground. The chief's pet identity and equipment are never substituted.
inline void scoutLeader(uint16_t *row,int y,const uint16_t *art,int center,int feet,int height) {
  if (!art || height<=0) return;
  constexpr int sw=36, sh=38;
  const int width=sw*height/sh, sy=y-(feet-height);
  if (sy<0 || sy>=height) return;
  for (int x=0;x<width;++x) {
    const uint16_t c=art[(sy*sh/height)*sw+x*sw/width];
    const int dx=center-width/2+x;
    if (unsigned(dx)<320u && c!=chiefVisual::transparent) row[dx]=c;
  }
}
inline void arena(uint16_t *row,int y,const Frame &f,const dungeonParty::Formation &party,
                  const uint16_t *chief,int artW,int artH,int idleHeight,int idleFeet,int centerX, chieftain::Equipment equipment,
                  const uint16_t *scout=nullptr,bool lieutenant=false,
                  const warbandCombatScene::Group *recruits=nullptr) {
  const int worldY=y-arenaTop+10;
  for (int x=0;x<width;++x) {
    const int tile=(x+((y/16)&1)*12)/24;
    const bool seam=y%16==0 || (x+((y/16)&1)*12)%24==0;
    row[x]=y<76 ? (seam?0x20c5:0x2947) : seam?0x20c5:((tile+y/16)%3?0x3188:0x39c9);
    if (y<56 && (x%80<6 || x%80>73)) row[x]=0x1083;
  }
  // Actual moving roster and its normal attack/projectile compositor.
  if (f.group) {
    party.draw(row,worldY,f.tick,true,false);
    party.strikes(row,worldY,uint32_t(f.tick)*100,244);
    if (recruits) recruits->paint(row,worldY,f.tick);
  }
  if (f.group) {
    monster(row,worldY,277-wave(f.tick+3,17),95+wave(f.tick,11),2,f.tick%5,f.combat.skulls);
    monster(row,worldY,291-wave(f.tick+8,23),159-wave(f.tick,13),2,f.tick%7,f.combat.skulls);
  }
  // The actual ranged projectile vocabulary and a short melee sweep; purely
  // visual cues using the existing seat's art, never an archetype assignment.
  const int beat=(f.tick%12)*100;
  if (f.role==inner_circle::Archetype::Magic) {
    if (beat>=300 && beat<1000) {
      const int p=beat-300, x=f.chiefX+10+(f.foeX-f.chiefX-10)*p/700;
      const int h=f.chiefFeet-28+(f.foeFeet-30-f.chiefFeet+28)*p/700-p*(700-p)/14000;
      const int d=abs(worldY-h);
      if (d<=5) {
        span(row,x-(5-d),2*(5-d)+1,0x67ff);
        if (d<=2) span(row,x-2,5,0xefff);
      }
    }
  } else if (f.ranged) {
    const int age=beat-anim5::release(40,false);
    if (age>=0) anim5::draw(row,worldY,age,f.chiefX+10,f.chiefFeet-28,
                          f.foeX,f.foeFeet-40,40,false);
  } else if (beat>=400 && beat<800) {
    const int dy=worldY-(f.chiefFeet-28);
    if (abs(dy)<18) {
      const int x=f.chiefX+42-abs(dy)/2;
      span(row,x,4,0xffdf);
    }
  }
  if (f.role==inner_circle::Archetype::Stealth && beat>=650 && beat<950) {
    const int dy=worldY-(f.chiefFeet-30);
    if (abs(dy)<15) {
      const int x=f.chiefX+33+abs(dy)/2;
      span(row,x,3,0xbcbf);
      span(row,x-7,2,0x809f);
    }
  }
  monster(row,worldY,f.foeX,f.foeFeet,3,f.tick%10,f.combat.skulls);
  // Small exchange sparks outside the chief silhouette.
  if (f.tick%8<3 && abs(worldY-(f.foeFeet-32))<5) {
    const int x=f.foeX-29;
    span(row,x-3,7,gold);
  }
  // The identifiable leader is deliberately the foreground layer. A larger
  // resting-silhouette scale and golden marker distinguish them from scouts.
  const int targetHeight=f.group?42:64;
  if (lieutenant) scoutLeader(row,worldY,scout,f.chiefX,f.chiefFeet,targetHeight);
  else {
    chiefVisual::Sprite sprite(chief,artW,artH,idleHeight,idleFeet,centerX,
                              f.chiefX,f.chiefFeet,targetHeight,equipment);
    sprite.paint(row,worldY);
  }
  // Original marker remains for early tiers; the crown itself marks higher tiers.
  if(lieutenant || equipment<chieftain::Equipment::Crown) {
    const int marker=f.chiefFeet-targetHeight-12;
    if (worldY>=marker && worldY<marker+5) {
      const int half=5-(worldY-marker);
      span(row,f.chiefX-half,2*half+1,gold);
    }
  }

}
inline void paint(uint16_t *row,int y,const Frame &f,const dungeonParty::Formation &party,
                  const uint16_t *chief,int artW,int artH,int idleHeight,int idleFeet,int centerX,
                  const char *name, chieftain::Equipment equipment=chieftain::Equipment::Original,
                  const uint16_t *scout=nullptr,bool lieutenant=false,
                  const warbandCombatScene::Group *recruits=nullptr) {
  if (y>=arenaTop && y<arenaBottom) {
    arena(row,y,f,party,chief,artW,artH,idleHeight,idleFeet,centerX,equipment,scout,lieutenant,recruits);
    return;
  }
  for (int x=0;x<width;++x) row[x]=panelColor;
  if (y<arenaTop) {
    text(row,y,68,4,f.group?"YOUR TRIBE":name,white,lieutenant && !f.group ? 1 : 2);
    text(row,y,252,4,f.group?"ENEMIES":"FOE",white,2);
    const auto hp=chieftain::health(f.combat,f.progress);
    healthBar(row,y,8,hp.player,0x56ab);
    healthBar(row,y,192,hp.enemy,0xe2c8);
    for (unsigned i=0;i<f.combat.skulls;++i)
      skull(row,y,160-int(f.combat.skulls)*5+int(i)*10,3,1,gold);
    die(row,y,f.combat.die);
  } else {
    char timer[16];
    snprintf(timer,sizeof timer,"%u:%02u",f.left/60,f.left%60);
    text(row,y,44,211,f.group?"BATTLE":"DUEL",gold,1);
    text(row,y,44,222,timer,white,1);
    rect(row,y,84,198,152,38,0x6b6d);
    rect(row,y,85,199,150,36,0x2149);
    text(row,y,160,209,"BACK",white,2);
    text(row,y,274,212,"AUTO",white,1);
  }
}
} // namespace chiefScene
