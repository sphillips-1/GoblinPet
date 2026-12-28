// Host CPU scanline benchmark. All pixels are synthetic. No LCD, SPI or SD I/O.
#include "art_card_fixture.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "local_tribe.h"

int min(int a,int b){return a<b?a:b;}
int max(int a,int b){return a>b?a:b;}
int constrain(int x,int low,int high){return x<low?low:x>high?high:x;}
constexpr int displayWidth=320;
constexpr uint16_t petTransparent=0xf81f;
constexpr int petArtWidth=37, petArtHeight=29, FILE_READ=0;
static uint16_t stillScout[1][36*38], still[1];
static const uint16_t *petArt[15];
namespace localCamp { tribe::Save game; bool blocked=false; }
#include "anim2_attacks.h"
#include "clearing.h"
#include "dungeon_party.h"
#include "dungeon_scouts.h"
#include "camp_scene.h"

using Clock=std::chrono::steady_clock;
static volatile uint32_t sink;
static constexpr int frames=120;

static void measure(const char *scene,int scouts, bool battle) {
  localCamp::game={};
  for(int i=0;i<scouts;++i) localCamp::game.scouts[i]=40+i%18;
  dungeonParty::Formation party;
  party.prepare(localCamp::game);
  for(int i=0;i<18;++i) clearing::clips[i]={stillScout,1};
  std::vector<double> times;
  uint32_t hash=0;
  for(int f=-10;f<frames;++f) {
    uint16_t row[320];
    auto start=Clock::now();
    if(scene[0]=='c') {
      clearing::prepare((f+10)*120);
      int x=160,y=187;
      clearing::walk(x,y,-1,false);
      for(int line=0;line<192;++line) {
        std::fill(row,row+320,0);
        life::landscape(row,line);
        clearing::paint(row,line);
        life::effects(row,line);
        hash+=row[(line*17)%320];
      }
    } else {
      party.advance(battle,244);
      for(int line=0;line<180;++line) {
        std::fill(row,row+320,0);
        party.draw(row,line,(f+10)%192,battle,false);
        if(battle) party.strikes(row,line,(f+10)*100,244);
        hash+=row[(line*17)%320];
      }
    }
    auto end=Clock::now();
    if(f>=0) times.push_back(std::chrono::duration<double,std::milli>(end-start).count());
  }
  sink=hash;
  std::sort(times.begin(),times.end());
  std::printf("%s scouts=%d median=%.3fms p95=%.3fms max=%.3fms\n",
              scene,scouts,times[frames/2],times[(frames*95+99)/100-1],times.back());
}
int main() {
  for(int i=0;i<36*38;++i) stillScout[0][i]=(i%9)?uint16_t(i):petTransparent;
  std::fill(life::art::data,life::art::data+life::art::artBytes,1);
  // Synthetic attack rows exercise the real scanline compositor.
  static uint16_t offsets[100]{}, pixels[101];
  pixels[0]=100;
  for(int i=1;i<=100;++i) pixels[i]=(i%9)?i:petTransparent;
  for(auto &attack:dungeonParty::attacks) attack={offsets,pixels,1,80};
  for(int n:{0,4,24,65}) {
    measure("camp",n,false);
    measure("dungeon-walk",n,false);
    measure("dungeon-battle",n,true);
  }
}
