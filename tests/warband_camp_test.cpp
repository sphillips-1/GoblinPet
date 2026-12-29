#include "warband_camp.h"
#include <algorithm>
#include <cassert>
#include <cstring>
int main() {
  warbandCamp::Scene scene;
  unsigned none[4]={};
  scene.prepare(0,none,0);
  assert(scene.count==0 && !strcmp(scene.tierName(),"BEDROLLS"));
  unsigned all[4]={1,2,3,4};
  for (unsigned round=0;round<4;++round) {
    scene.prepare(round*6000,all,50);
    assert(scene.count==2 && scene.actors[0].leader==round);
    assert(scene.actors[1].leader==(round+1)%4);
    assert(!strcmp(scene.tierName(),"VILLAGE"));
  }
  unsigned sparse[4]={0,0,5,0};
  scene.prepare(0,sparse,200);
  assert(scene.count==1 && scene.actors[0].leader==2);
  assert(!strcmp(scene.tierName(),"FORTIFIED"));
  uint16_t sprite[36*38]; std::fill_n(sprite,36*38,0x1234);
  const uint16_t *frames[4]={nullptr,nullptr,sprite,nullptr};
  for (int y=-1;y<=240;++y) {
    uint16_t row[322]; std::fill_n(row,322,0xabcd);
    scene.paint(row+1,y,frames); scene.paintTier(row+1,y);
    assert(row[0]==0xabcd && row[321]==0xabcd);
  }
  uint16_t row[320]; std::fill_n(row,320,0);
  scene.paint(row,scene.actors[0].feet-1,frames);
  assert(row[scene.actors[0].x]==0x1234);
  scene.paint(nullptr,0,frames); scene.paint(row,0,nullptr);
  static uint8_t bank[warbandCamp::art::artBytes]{};
  const auto &tent=warbandCamp::art::Goblin_Tent_4;
  bank[tent.pixels]=1;
  bank[tent.palette+2]=0x34; bank[tent.palette+3]=0x12;
  std::fill_n(row,320,0);
  scene.prepare(0,none,0); scene.paintScenery(row,4,bank);
  assert(row[0]==0);
  scene.prepare(0,none,50); scene.paintScenery(row,4,bank);
  assert(row[0]==0x1234);
  scene.prepare(0,none,200); scene.paintScenery(row,62,bank);
  scene.paintScenery(nullptr,4,bank); scene.paintScenery(row,4,nullptr);
}
