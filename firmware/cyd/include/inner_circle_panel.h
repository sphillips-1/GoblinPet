#pragma once
// Shared LCD/host scanline surface. Touch uses the same rectangles as drawing.
#include "dungeon_party.h"
#include "anim5_projectiles.h"
#include "chieftain_panel.h"
#include "inner_circle_archetypes.h"

namespace inner_circle_panel {
using chiefPanel::Rect;
using inner_circle::Archetype;
struct Frame {
  const char *title = nullptr;
  const char *detail = nullptr;
  const char *hint = nullptr;
  Archetype role = Archetype::Unchosen;
  const char *labels[4] = {};
  unsigned count = 0; // Right-hand actions; Back is always the final index.
};

inline Rect action(int index, unsigned count) {
  if (count > 4 || index < 0 || unsigned(index) > count) return {0,0,0,0};
  if (unsigned(index) == count) return {4,3,72,34};
  return {154,44+38*index,162,34};
}
inline int hit(int x, int y, unsigned count) {
  if (count > 4) return -1;
  for (unsigned i=0; i<=count; ++i)
    if (action(int(i),count).contains(x,y)) return int(i);
  return -1;
}
inline const char *roleName(Archetype role) {
  switch (role) {
    case Archetype::Melee: return "MELEE";
    case Archetype::Ranged: return "RANGED";
    case Archetype::Stealth: return "STEALTH";
    case Archetype::Magic: return "MAGIC";
    default: return "UNCHOSEN";
  }
}
// Twelve-pixel original interface icons. The Stealth icon is crossed
// daggers, independent of the existing goblin sprite's weapon.
inline void icon(uint16_t *row,int y,Archetype role) {
  static constexpr const char *icons[4][12] = {
  {".....##.....",".....##.....","....####....","....####....","....####....","....####....","....####....","..########..",".....##.....",".....++.....",".....##.....","....####...."},
  {"...###......","..#...#.....",".#.....#....",".#.....#....",".#.....#....",".#.....#....",".#.....#....",".#.....#....","..#...#.....","...###......",".....+......",".....+......"},
  {".#........#.","..#......#..","...#....#...","....#..#....",".....##.....",".....##.....","....#..#....","...+....+...","..#......#..",".#........#.","............","............"},
  {"....####....","...#++++#...","...#+##+#...","....####....",".....##.....",".....##.....",".....##.....",".....##.....",".....##.....",".....##.....",".....##.....","....####...."}
  };
  if (!inner_circle::validArchetype(role) || y<68 || y>=116) return;
  const unsigned index=unsigned(role)-1;
  const int line=(y-68)/4;
  for (int x=0;x<12;++x) {
    const char c=icons[index][line][x];
    if (c!='.') chiefPanel::span(row,50+x*4,4,c=='+'?chiefScene::gold:0xded2);
  }
}
// Existing pixel lettering has no clip rectangle. Bound labels before drawing
// so long caller-provided strings cannot overlap adjacent controls.
inline void fittedText(uint16_t *row,int y,int center,int top,int width,
                       const char *label,uint16_t color,int scale=1) {
  if (!label || width<6 || scale<1 || scale>2) return;
  char fitted[33];
  int limit=width/(6*scale);
  if (limit>32) limit=32;
  int n=0;
  while(n<limit && label[n]) { fitted[n]=label[n]; ++n; }
  fitted[n]=0;
  chiefPanel::text(row,y,center,top,fitted,color,scale);
}
inline void circleButton(uint16_t *row,int y,Rect r,const char *label) {
  chiefPanel::rect(row,y,r.x,r.y,r.w,r.h,chiefPanel::border);
  chiefPanel::rect(row,y,r.x+1,r.y+1,r.w-2,r.h-2,0x2149);
  int scale=1;
  if (label) {
    int n=0;
    while(n<=12 && label[n]) ++n;
    if(n<=12 && n*12<=r.w-8) scale=2;
  }
  fittedText(row,y,r.x+r.w/2,r.y+(r.h-7*scale)/2,r.w-8,label,chiefPanel::white,scale);
}
inline void paint(uint16_t *row,int y,const Frame &f) {
  if (!row || y<0 || y>=240) return;
  for (int x=0;x<320;++x) row[x]=chiefPanel::background;
  fittedText(row,y,198,10,232,f.title,chiefScene::gold,2);
  chiefPanel::rect(row,y,4,44,140,188,chiefPanel::border);
  chiefPanel::rect(row,y,5,45,138,186,chiefPanel::card);
  chiefPanel::rect(row,y,40,58,68,66,chiefPanel::border);
  chiefPanel::rect(row,y,42,60,64,62,chiefPanel::background);
  icon(row,y,f.role);
  fittedText(row,y,74,132,132,f.detail,chiefPanel::white);
  fittedText(row,y,74,149,132,f.hint,chiefPanel::white);
  fittedText(row,y,74,176,132,roleName(f.role),chiefScene::gold);
  if (f.count<=4) {
    for(unsigned i=0;i<f.count;++i) circleButton(row,y,action(int(i),f.count),f.labels[i]);
    circleButton(row,y,action(int(f.count),f.count),"BACK");
    fittedText(row,y,235,207,158,"TAP TO SELECT",chiefPanel::white);
  }
}
} // namespace inner_circle_panel
