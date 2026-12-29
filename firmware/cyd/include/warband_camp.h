#pragma once
// Bounded, cosmetic representatives for automatically recruited followers.
// Frames come from the existing camp class clips. No save slots are created.
#include "pixel_ui.h"
#include "warband.h"

namespace warbandCamp {
namespace art {
#include "goblin_tiles.h"
// Draw the existing indexed camp artwork from the shared camp art bank.
inline void draw(uint16_t *row,int y,const uint8_t *data,const Tile &tile,int left,int top,int size) {
  if (!row || !data || size<=0 || y<top || y>=top+size) return;
  const int sy=(y-top)*tile.height/size;
  for (int x=0;x<size;++x) {
    const int dx=left+x;
    if (unsigned(dx)>=320) continue;
    const unsigned index=data[tile.pixels+sy*tile.width+x*tile.height/size];
    if (!index) continue;
    const unsigned p=tile.palette+2*index;
    row[dx]=uint16_t(data[p] | (unsigned(data[p+1])<<8));
  }
}
} // namespace art
constexpr unsigned capacity = 2;
struct Actor { int x=0, feet=0; unsigned leader=0; bool mirrored=false; };
struct Scene {
  Actor actors[capacity]{};
  unsigned count=0;
  warband::CampTier tier=warband::CampTier::Bedrolls;

  void prepare(uint32_t ms,const unsigned (&recruits)[4],uint64_t earned) {
    tier=warband::campTier(earned);
    count=0;
    // Rotate through the warbands, so every nonempty band is represented.
    const unsigned first=(ms/6000u)%4;
    for (unsigned n=0;n<4 && count<capacity;++n) {
      unsigned leader=(first+n)%4;
      if (!recruits[leader]) continue;
      const unsigned phase=(ms/45u+leader*37u)%160u;
      const int offset=int(phase<80 ? phase : 160-phase);
      Actor &a=actors[count++];
      a.leader=leader;
      a.x=24+int(leader)*64+offset/2;
      a.feet=132+int(leader%2)*7;
      a.mirrored=phase>=80;
    }
  }
  // Sprite frames are 36x38 source pixels; depth makes these smaller than
  // foreground leaders. Paint behind the existing camp actors.
  void paint(uint16_t *row,int y,const uint16_t *const frames[4]) const {
    if (!row || !frames) return;
    for (unsigned i=0;i<count;++i) {
      const Actor &a=actors[i];
      const uint16_t *frame=frames[a.leader];
      const int sy=y-(a.feet-38);
      if (!frame || sy<0 || sy>=38) continue;
      for (int x=0;x<36;++x) {
        const int dx=a.x-18+x;
        const uint16_t color=frame[sy*36+(a.mirrored ? 35-x : x)];
        if (unsigned(dx)<320 && color!=0xf81f) row[dx]=color;
      }
    }
  }
  const char *tierName() const {
    switch (tier) {
      case warband::CampTier::Village: return "VILLAGE";
      case warband::CampTier::Fortified: return "FORTIFIED";
      default: return "BEDROLLS";
    }
  }
  void paintTier(uint16_t *row,int y) const {
    if (!row || y<0 || y>=19) return;
    pixelUi::rect(row,y,248,3,68,16,0x1083);
    pixelUi::rect(row,y,249,4,66,14,0x2149);
    pixelUi::text(row,y,282,8,tierName(),0xffdf);
  }
  // Additional scenery is painted over the backdrop and behind all actors.
  void paintScenery(uint16_t *row,int y,const uint8_t *data) const {
    if (tier==warband::CampTier::Bedrolls) return;
    art::draw(row,y,data,art::Goblin_Tent_4,0,4,66);
    art::draw(row,y,data,art::wep_rack_1,65,54,39);
    if (tier!=warband::CampTier::Fortified) return;
    art::draw(row,y,data,art::Goblin_Tent_3,248,4,66);
    for (int x=0;x<320;x+=32) art::draw(row,y,data,art::camp_fence,x,62,32);
    art::draw(row,y,data,art::Totem,214,52,35);
  }
};
} // namespace warbandCamp
