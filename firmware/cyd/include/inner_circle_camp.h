#pragma once
// Shared 320x240 camp compositor. Coordinates are screen pixels and each
// position is anchored at the leader's feet. Sprite data is supplied by the
// caller from the existing stable-slot art cache.
#include "camp_motion.h"
#include "chieftain_training.h"
#include "pixel_ui.h"

namespace circleCamp {
constexpr uint16_t transparent=0xf81f, outline=0x1083, panel=0x2149,
  gold=0xff45, white=0xffdf, muted=0x6b6d, green=0x76e5;

struct Leader {
  // Zero denotes the chief, 1..65 a stable scout slot, -1 a vacant position.
  int slot=-1;
  inner_circle::Archetype role=inner_circle::Archetype::Unchosen;
  chieftain::Activity activity=chieftain::Activity::Idle;
  unsigned progress=0;
  bool patrol=false;
};
enum class Status { Ready, Training, Mentoring, Battle, Recovery };
inline Status status(chieftain::Activity a) {
  using chieftain::Activity;
  switch (a) {
    case Activity::Training: return Status::Training;
    case Activity::Mentoring: return Status::Mentoring;
    case Activity::Duel: case Activity::Warleading: return Status::Battle;
    case Activity::DuelRecovery: case Activity::WarRecovery: return Status::Recovery;
    default: return Status::Ready;
  }
}
// Small original symbols remain legible against the animated scenery.
inline void symbol(uint16_t *row,int y,int x,int top,unsigned icon,uint16_t color) {
  static constexpr uint8_t masks[10][8]={
    {0x18,0x18,0x3c,0x3c,0x7e,0x18,0x18,0x3c}, // sword
    {0x30,0x48,0x44,0x42,0x42,0x44,0x48,0x30}, // bow
    {0x42,0x66,0x3c,0x18,0x18,0x3c,0x66,0x42}, // crossed daggers
    {0x18,0x24,0x24,0x18,0x18,0x18,0x18,0x18}, // staff
    {0x42,0x66,0x7e,0x7e,0x7e,0x7e,0x7e,0x7e}, // crown
    {0x18,0x3c,0x7e,0x18,0x18,0x18,0x18,0x3c}, // training
    {0x7e,0x42,0x5a,0x5a,0x5a,0x5a,0x42,0x7e}, // mentoring
    {0x42,0x66,0x3c,0x18,0x18,0x3c,0x66,0x42}, // battle
    {0x18,0x18,0x18,0x7e,0x7e,0x18,0x18,0x18}, // recovery
    {0x18,0x18,0x18,0x7e,0x7e,0x18,0x18,0x18}  // vacant
  };
  if (!row || icon>=10 || y<top || y>=top+8) return;
  const uint8_t bits=masks[icon][y-top];
  for (int i=0;i<8;++i) if (bits & (0x80>>i)) pixelUi::span(row,x+i,1,color);
}
inline int roleIcon(inner_circle::Archetype role) {
  return inner_circle::validArchetype(role) ? int(role)-1 : -1;
}
// Existing class art provides a recognizable weapon silhouette for each
// confirmed role. This is a visual choice only. The appointed save slot and
// its original class ID remain unchanged. Unchosen roles use the slot's art.
inline int roleScoutId(inner_circle::Archetype role,int fallbackId) {
  using inner_circle::Archetype;
  switch (role) {
    case Archetype::Melee: return 42;   // Soldier
    case Archetype::Ranged: return 40;  // Archer
    case Archetype::Stealth: return 43; // Swordsman
    case Archetype::Magic: return 48;   // Wizard
    default: return fallbackId;
  }
}
// Keep at most six visible people after activation. Four is the existing
// ordinary-scout limit. Appointed leaders reserve their own visible places.
inline int scoutCapacity(bool active,unsigned appointed) {
  if (!active || !appointed) return 4;
  if (appointed>=3) return 2;
  return int(5-appointed);
}
// The lower-left lane is occupied by the leaders' approach routes. Use the
// upper clearing for that lane while the Inner Circle is present.
inline int scoutLane(bool active,unsigned appointed,int capacity,int lane) {
  if (!active || !appointed) return lane;
  if (capacity==2) return lane==0 ? 0 : 3;
  if (capacity==3) return lane==2 ? 3 : lane;
  return lane==2 ? 4 : lane;
}
inline int statusIcon(Status s) {
  switch (s) {
    case Status::Training: return 5;
    case Status::Mentoring: return 6;
    case Status::Battle: return 7;
    case Status::Recovery: return 8;
    default: return -1;
  }
}
inline void badge(uint16_t *row,int y,int x,int top,unsigned icon,uint16_t color) {
  pixelUi::rect(row,y,x-2,top-2,12,12,outline);
  pixelUi::rect(row,y,x-1,top-1,10,10,panel);
  symbol(row,y,x,top,icon,color);
}
// Three permanent cosmetic trophies. Each catalog bit has a fixed silhouette
// and camp position, independent of roster order.
inline void trophy(uint16_t *row,int y,int x,int top,unsigned id,unsigned scale,bool owned) {
  static constexpr const char *art[3][10]={
    {"..##..##..",".#++##++#.","#++++++++#","#++####++#",".#++++++#.",
     "..#++++#..","...####...","....##....","...####...","..######.."},
    {"...####...","..#++++#..",".#++##++#.","#++#++#++#","#++#++#++#",
     ".#++##++#.","..#++++#..","...####...","..######..","..######.."},
    {"#..#..#..#",".#.#..#.#.","..##..##..","...####...","....##....",
     "...#++#...","...####...","....##....","...####...","..######.."}
  };
  if (!row || id>=3 || !scale || y<top || y>=top+int(10*scale)) return;
  const char *line=art[id][(y-top)/scale];
  const uint16_t color=id==0 ? 0xfbe0 : id==1 ? 0xc618 : 0x9dff;
  for (unsigned i=0;i<10;++i) if (line[i]!='.')
    pixelUi::span(row,x+int(i*scale),scale,owned ? (line[i]=='+' ? color : outline) : 0x4208);
}
inline void campTrophies(uint16_t *row,int y,uint8_t mask) {
  for (unsigned i=0;i<3;++i) if (mask & (1u<<i))
    trophy(row,y,135+int(i)*17,138,i,1,true);
}
inline void campShield(uint16_t *row,int y,unsigned readiness) {
  if (!row || y<94 || y>=112) return;
  const int half=y<105 ? 8 : (112-y)*8/7;
  pixelUi::span(row,177-half,half*2,gold);
  if (half>2) pixelUi::span(row,179-half,half*2-4,
    y>=110-int(readiness>100 ? 100 : readiness)*14/100 ? green : panel);
}
// The chief keeps the original pet artwork. A small weapon at the hand
// identifies the chosen role even when the original art carries a sword.
inline void chiefWeapon(uint16_t *row,int y,int x,int feet,inner_circle::Archetype role) {
  const int r=roleIcon(role), sy=y-(feet-38);
  if (!row || r<0 || sy<0 || sy>=22) return;
  static constexpr const char *weapons[4][22]={
    {"..........##",".........#*#","........#**#",".......#**#.","......#**#..",".....#**#....","....#**#.....","...#**#......","..#**#.......",".#**#........","#++#.........",".###+........","..#+#........","..#++#.......","...##........",".............",".............",".............",".............",".............",".............","............."},
    {"..####......",".#*...#.....","#*.....#....","#*......#...","#*.......#..","#*........#.","#*........#.","#*.........#","#*.........#","#*.........#","#*.........#","#*........#.","#*........#.","#*.......#..","#*......#...","#*.....#....",".#*...#.....","..####......","............","............","............","............"},
    {"#..........#","#*........*#",".#*......*#.","..#*....*#..","...#*..*#...","....#**#....",".....##.....","....#**#....","...#++*#....","..#++##+....",".#++#..#+...","#++#....#+..","###......#+.","..........#.","............","............","............","............","............","............","............","............"},
    {"....####....","...#*++*#...","..#*++++*#..","..#*++++*#..","...#*++*#...","....####....",".....##.....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....#*#....",".....###....","............","............"}
  };
  for (int sx=0;sx<12;++sx) {
    const char c=weapons[r][sy][sx];
    if (c!='.') pixelUi::span(row,x+17+sx,1,c=='#'?outline:c=='+'?gold:white);
  }
}
struct Scene {
  campMotion::Position position[4];
  Leader leaders[4];

  static int stationX(unsigned i) {
    const int x[4]={160,42,100,272};
    return i<4 ? x[i] : 0;
  }
  static int stationY(unsigned i) {
    const int y[4]={187,163,187,170};
    return i<4 ? y[i] : 0;
  }
  // Each leader has a separate depth lane. Visits to the fire, training
  // grounds and resting places alternate with a short pause at each stop.
  // Interpolation supplies a moving destination, while Position limits the
  // actual on-screen speed when a leader returns from an activity.
  static void roamingTarget(unsigned i,uint32_t now,int &x,int &y) {
    struct Stop { int x,y; };
    static constexpr Stop routes[3][6]={
      {{42,163},{86,146},{143,141},{104,150},{66,157},{93,146}},
      {{100,187},{55,181},{115,175},{132,171},{93,183},{48,188}},
      {{272,170},{231,164},{184,153},{218,159},{270,176},{237,174}}
    };
    if (i<1 || i>3) { x=stationX(i); y=stationY(i); return; }
    const uint32_t phase=(now+uint32_t(i-1)*2300u)%48000u;
    const unsigned leg=phase/8000u, next=(leg+1)%6;
    const uint32_t elapsed=phase%8000u;
    const int t=elapsed<1600 ? 0 : int(elapsed-1600);
    const Stop a=routes[i-1][leg], b=routes[i-1][next];
    x=a.x+(b.x-a.x)*t/6400;
    y=a.y+(b.y-a.y)*t/6400;
  }
  bool present(unsigned i) const { return i<4 && (i==0 || leaders[i].slot>0); }
  static void patrolTarget(unsigned i,uint32_t now,int &x,int &y) {
    // Follow the clearing's perimeter in a separate depth lane.
    static constexpr int xs[]={18,75,160,245,302,245,160,75};
    static constexpr int ys[]={143,137,135,137,143,188,190,188};
    uint32_t phase=(now+i*1700u)%48000u;
    unsigned a=phase/6000u,b=(a+1)%8;
    int t=int(phase%6000u);
    x=xs[a]+(xs[b]-xs[a])*t/6000;
    y=ys[a]+(ys[b]-ys[a])*t/6000;
  }
  // The chief's existing care/motion system owns its anchor. Other leaders
  // walk towards individual destinations, returning to their station while
  // away. Vacancies remain fixed and can be tapped to appoint a leader.
  void prepare(uint32_t now,const Leader *input,int chiefX,int chiefFeet,int step,bool direct=false) {
    for (unsigned i=0;i<4;++i) {
      leaders[i]=input[i];
      int x=stationX(i), y=stationY(i);
      if (leaders[i].patrol) {
        patrolTarget(i,now,x,y);
        position[i].approach(x,y,step,direct);
      } else if (!i) {
        if (status(leaders[i].activity)==Status::Ready) { x=chiefX; y=chiefFeet; }
        position[i].approach(x,y,step,true);
      } else if (!present(i)) position[i].approach(x,y,step,true);
      else {
        const bool ready=status(leaders[i].activity)==Status::Ready;
        if (ready) roamingTarget(i,now,x,y);
        position[i].approach(x,y,step,direct);
      }
    }
  }
  // Generous touch targets follow the same anchors as the drawn actors.
  // Closest torso wins where targets overlap.
  int hit(int x,int y) const {
    int best=-1, distance=0x7fffffff;
    for (unsigned i=0;i<4;++i) {
      const int cx=position[i].x, feet=position[i].y;
      const int dx=x-cx, dy=y-(feet-(present(i)?22:14));
      if (abs(dx)>25 || dy< -35 || dy>25) continue;
      const int d=dx*dx+dy*dy;
      if (d<distance) { distance=d; best=int(i); }
    }
    return best;
  }
  void paint(uint16_t *row,int y,const uint16_t *const sprites[4]) const {
    if (!row || y<0 || y>=196) return;
    for (unsigned i=0;i<4;++i) {
      const int x=position[i].x, feet=position[i].y;
      const auto state=status(leaders[i].activity);
      if (!present(i)) {
        // An empty stone plinth and plus sign mark an appointable position.
        int dy=y-feet;
        if (dy>=-3 && dy<=4) {
          const int w=dy<0 ? 15+dy*2 : 16-dy*2;
          pixelUi::span(row,x-w,w*2,outline);
          if (dy>=-1 && dy<=2) pixelUi::span(row,x-w+2,w*2-4,muted);
        }
        badge(row,y,x-4,feet-22,9,gold);
        static constexpr const char *numbers[]={"","1","2","3"};
        pixelUi::text(row,y,x+13,feet-20,numbers[i],white);
        continue;
      }
      if (i && sprites && sprites[i]) {
        const int sy=y-(feet-76);
        if (sy>=0 && sy<76) for (int sx=0;sx<36;++sx) {
          uint16_t c=sprites[i][(sy/2)*36+sx];
          if (c==transparent) continue;
          if (state!=Status::Ready) c=uint16_t(((c & 0xf7de)>>1)|0x2104);
          pixelUi::span(row,x-36+sx*2,2,c);
        }
      }
      if (!i && state==Status::Ready) chiefWeapon(row,y,x,feet,leaders[i].role);
      // When the chief is away the regular pet sprite is absent. A crown
      // marker keeps the position identifiable and accessible during activity.
      if (!i && state!=Status::Ready) badge(row,y,x-4,feet-29,4,gold);
      if (!i && state==Status::Ready) badge(row,y,x-4,feet-53,4,gold);
      const int role=roleIcon(leaders[i].role);
      if (role>=0) badge(row,y,x-20,feet-48,unsigned(role),gold);
      const int icon=statusIcon(state);
      if (leaders[i].patrol) badge(row,y,x+11,feet-48,8,green);
      if (icon>=0) {
        badge(row,y,x+11,feet-48,unsigned(icon),white);
        pixelUi::rect(row,y,x-13,feet+1,26,4,outline);
        unsigned pct=leaders[i].progress>100 ? 100 : leaders[i].progress;
        pixelUi::rect(row,y,x-12,feet+2,24,2,muted);
        pixelUi::rect(row,y,x-12,feet+2,int(24*pct/100),2,green);
      }
    }
  }
};
} // namespace circleCamp
