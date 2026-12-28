#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

using std::abs;

constexpr int displayWidth=320;
constexpr uint16_t petTransparent=0xf81f;
int min(int a,int b){return a<b?a:b;}
int max(int a,int b){return a>b?a:b;}
int constrain(int x,int a,int b){return x<a?a:x>b?b:x;}
#include "dungeon_party.h"

namespace clearing {
constexpr int walkW=36, walkH=38;
struct Clip { const uint16_t (*frames)[walkW*walkH]; int count; };
Clip clips[18];
}
namespace artAnimation {
struct Strip { int frames,feet,top,height; const uint16_t *rows,*pixels; };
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

int main() {
  for (auto &clip:clearing::clips) clip={stillScout,1};
  for (int size:{0,1,8,9,65}) {
    tribe::Save save;
    for (int i=0;i<size;++i) save.scouts[i]=40;
    dungeonParty::Formation party;
    party.prepare(save);
    assert(party.count==size && party.visibleCount()==size);
    party.spacedCombat=true;
    assert(party.visibleCount()==(size>8?8:size));
    for (int t=0;t<60;++t) {
      party.advance(true,244);
      for (int i=0;i<party.visibleCount();++i) {
        const auto &p=party.poses[party.scouts[i].slot-1];
        assert(p.x+party.width<=320 && p.feet<=169);
        assert(party.order[i]==i);
      }
      uint16_t guarded[322];
      for (auto &pixel:guarded) pixel=petTransparent;
      party.draw(guarded+1,t*2,t,true,false);
      assert(guarded[0]==petTransparent && guarded[321]==petTransparent);
      party.strikes(guarded+1,t*2,t*100,244);
      assert(guarded[0]==petTransparent && guarded[321]==petTransparent);
    }
    party.spacedCombat=false;
    assert(party.visibleCount()==size);
    party.advance(false,244);
    assert(party.count==size && save.party()==size+1);
  }
}
