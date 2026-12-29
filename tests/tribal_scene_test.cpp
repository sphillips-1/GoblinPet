#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
using std::abs;
constexpr int displayWidth=320;
constexpr uint16_t petTransparent=0xf81f;
int min(int a,int b){return a<b?a:b;}
int max(int a,int b){return a>b?a:b;}
int constrain(int x,int a,int b){return x<a?a:x>b?b:x;}
#include "dungeon_party.h"
namespace localCamp { tribe::Save game; bool blocked=false; }
#include "clearing.h"
#include "camp_scene.h"
namespace artAnimation {
struct Strip { int frames,feet,top,height; const uint16_t *rows,*pixels; };
struct Cache { const uint16_t *ant,*cat; Strip walk[18],primary[18],hurt[18],special[11]; };
Cache active{};
}
const uint16_t *petArt[15];
constexpr int petArtWidth=37,petArtHeight=29;
const uint16_t still[1]={};
const uint16_t stillScout[1][clearing::walkW*clearing::walkH]={};
namespace anim2 {
struct Clip { int left,w; const uint16_t *line(int,int,int) const {return nullptr;} };
const Clip *pick(int,int){return nullptr;}
}
#include "dungeon_scouts.h"
#include "tribal_scene.h"
int main() {
  tribalScene::Frame f;
  f.fight={80,85,2,4};
  for (auto &p:f.population) p=20;
  tribalScene::Actor actors[11];
  for (unsigned t=0;t<5000;t+=100) {
    f.ms=t;
    unsigned n=f.actors(actors);
    assert(n==11);
    for (unsigned i=1;i<n;++i) assert(actors[i-1].feet<=actors[i].feet);
  }
  uint16_t sprite[36*38]; std::fill_n(sprite,36*38,0x1234);
  tribalScene::Art art;
  for (auto &p:art.leaders) p=sprite;
  for (int y=-1;y<=240;++y) {
    uint16_t row[322]; std::fill_n(row,322,0xabcd);
    f.paint(row+1,y,art);
    assert(row[0]==0xabcd && row[321]==0xabcd);
  }
  f.paint(nullptr,0,art);
  for (auto &p:f.population) p=0;
  f.fight.skulls=1;
  assert(f.actors(actors)==2);
}
