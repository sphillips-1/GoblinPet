// Exercise the real dungeon draw path with a synthetic special-animation row.
// No private artwork or device libraries are needed.
#include <stdint.h>
#include <stdlib.h>

#define CHECK(condition) do { if (!(condition)) return 1; } while (0)

constexpr int displayWidth = 320;
constexpr uint16_t petTransparent = 0xf81f;
int min(int a,int b){return a<b?a:b;}
int max(int a,int b){return a>b?a:b;}
int constrain(int x,int low,int high){return x<low?low:x>high?high:x;}

#include "dungeon_party.h"

// Only the renderer's animation bindings need these host stand-ins.
namespace clearing {
constexpr int walkW=36, walkH=38;
struct Clip {const uint16_t (*frames)[walkW*walkH];int count;};
Clip clips[18];
}
namespace artAnimation {
struct Strip {int frames,feet,top,height;const uint16_t *rows,*pixels;};
struct Cache {
  const uint16_t *ant,*cat;
  Strip walk[18],primary[18],hurt[18],special[11];
};
Cache active{};
}
const uint16_t *petArt[15];
constexpr int petArtWidth=37, petArtHeight=29;
const uint16_t still[1]={};
const uint16_t stillScout[1][clearing::walkW*clearing::walkH]={};
namespace anim2 {
struct Clip {
  int left,w;
  const uint16_t *line(int,int,int) const {return nullptr;}
};
const Clip *pick(int,int){return nullptr;}
}
#include "dungeon_scouts.h"

int main(){
  const uint16_t offsets[]={0};
  uint16_t pixels[51];
  pixels[0]=0x3264;
  for(int i=1;i<51;i++)pixels[i]=0xf800;
  dungeonParty::anim4::specials[0].clip={offsets,pixels,0,1,1,0};
  tribe::Save save;
  save.scouts[0]=44;
  dungeonParty::Formation party;
  party.prepare(save);
  party.order[0]=0;
  for(int width=40;width<=46;width+=6){
    party.width=width;
    for(int direction=0;direction<2;direction++){
      bool returning=direction!=0;
      uint16_t guarded[displayWidth+2];
      for(auto &pixel:guarded)pixel=0x1234;
      party.poses[0]={44,1,220,100};
      party.draw(guarded+1,99,7,true,returning);
      int center=220+width/2;
      CHECK(guarded[1+(returning?319-center:center)]==0xf800);
      CHECK(guarded[0]==0x1234 && guarded[321]==0x1234);
      for(auto &pixel:guarded)pixel=0x1234;
      party.poses[0].x=250;
      party.draw(guarded+1,99,7,true,returning);
      CHECK(guarded[1+(returning?0:319)]==0xf800);
      CHECK(guarded[0]==0x1234 && guarded[321]==0x1234);
    }
  }
}
