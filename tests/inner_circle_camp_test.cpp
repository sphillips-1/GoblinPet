#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include "inner_circle_camp.h"

namespace {
using inner_circle::Archetype;
using chieftain::Activity;
circleCamp::Leader leaders[4]={
  {0,Archetype::Melee,Activity::Idle,0},
  {1,Archetype::Ranged,Activity::Idle,0},
  {2,Archetype::Stealth,Activity::Idle,0},
  {3,Archetype::Magic,Activity::Idle,0}
};
uint16_t art[36*38];
const uint16_t *sprites[4]={nullptr,art,art,art};
void checks() {
  using circleCamp::Status;
  assert(circleCamp::status(Activity::Idle)==Status::Ready);
  assert(circleCamp::status(Activity::Training)==Status::Training);
  assert(circleCamp::status(Activity::Mentoring)==Status::Mentoring);
  assert(circleCamp::status(Activity::Duel)==Status::Battle);
  assert(circleCamp::status(Activity::Warleading)==Status::Battle);
  assert(circleCamp::status(Activity::DuelRecovery)==Status::Recovery);
  assert(circleCamp::status(Activity::WarRecovery)==Status::Recovery);
  for (unsigned i=1;i<=4;++i) assert(circleCamp::roleIcon(Archetype(i))==int(i-1));
  assert(circleCamp::roleIcon(Archetype::Unchosen)==-1);
  const int roleArt[]={42,40,43,48};
  for (unsigned i=1;i<=4;++i) assert(circleCamp::roleScoutId(Archetype(i),57)==roleArt[i-1]);
  assert(circleCamp::roleScoutId(Archetype::Unchosen,57)==57);
  assert(circleCamp::statusIcon(Status::Ready)==-1);
  for (Status s : {Status::Training,Status::Mentoring,Status::Battle,Status::Recovery})
    assert(circleCamp::statusIcon(s)>=5);

  for (unsigned appointed=0;appointed<=4;++appointed) {
    assert(circleCamp::scoutCapacity(false,appointed)==4);
    const int capacity=circleCamp::scoutCapacity(true,appointed);
    assert(capacity>=2 && capacity<=4);
    bool used[5]={};
    for (int lane=0;lane<capacity;++lane) {
      assert(circleCamp::scoutLane(false,appointed,capacity,lane)==lane);
      const int mapped=circleCamp::scoutLane(true,appointed,capacity,lane);
      assert(mapped>=0 && mapped<5 && !used[mapped]);
      used[mapped]=true;
    }
  }
  assert(circleCamp::scoutCapacity(true,3)==2);
  assert(circleCamp::scoutLane(true,3,2,1)==3);
  assert(circleCamp::scoutLane(true,2,3,2)==3);
  assert(circleCamp::scoutLane(true,1,4,2)==4);

  // Exercise every original role weapon and status glyph on guarded rows.
  for (unsigned role=1;role<=4;++role) {
    unsigned pixels=0;
    for (int y=0;y<240;++y) {
      uint16_t row[322]; std::fill_n(row,322,0xabcd);
      circleCamp::chiefWeapon(row+1,y,160,187,Archetype(role));
      circleCamp::chiefWeapon(row+1,y,310,187,Archetype(role));
      pixels+=std::count_if(row+1,row+321,[](uint16_t c){return c!=0xabcd;});
      assert(row[0]==0xabcd && row[321]==0xabcd);
    }
    assert(pixels>0);
  }
  uint16_t icons[322]; std::fill_n(icons,322,0xabcd);
  for (unsigned icon=0;icon<10;++icon)
    for (int y=0;y<8;++y) circleCamp::symbol(icons+1,y,-2,0,icon,0xffff);
  circleCamp::symbol(icons+1,0,0,0,10,0xffff);
  circleCamp::symbol(nullptr,0,0,0,0,0xffff);
  circleCamp::chiefWeapon(nullptr,0,0,0,Archetype::Melee);
  assert(icons[0]==0xabcd && icons[321]==0xabcd);
  int x=0,y=0;
  circleCamp::Scene::roamingTarget(0,0,x,y);
  assert(x==circleCamp::Scene::stationX(0) && y==circleCamp::Scene::stationY(0));
  for (unsigned i=1;i<4;++i) {
    int lastX=0,lastY=0; circleCamp::Scene::roamingTarget(i,0,lastX,lastY);
    bool moved=false;
    for (uint32_t t=120;t<48000;t+=120) {
      circleCamp::Scene::roamingTarget(i,t,x,y);
      moved|=x!=lastX || y!=lastY;
      assert(x>=0 && x<320 && y>=0 && y<196);
      lastX=x; lastY=y;
    }
    assert(moved);
  }

  circleCamp::Scene scene;
  for (unsigned i=0;i<3;++i) for (int y=130;y<155;++y) {
    uint16_t row[322]; std::fill_n(row,322,0xabcd);
    circleCamp::trophy(row+1,y,20,135,i,2,true);
    circleCamp::trophy(row+1,y,60,135,i,2,false);
    circleCamp::campTrophies(row+1,y,7);
    circleCamp::campShield(row+1,y,75);
    assert(row[0]==0xabcd && row[321]==0xabcd);
  }
  leaders[1].patrol=true;
  for (uint32_t t=0;t<48000;t+=120) {
    circleCamp::Scene::patrolTarget(1,t,x,y);
    assert(x>=0 && x<320 && y>=0 && y<196);
  }
  scene.prepare(0,leaders,160,187,4);
  leaders[1].patrol=false;
  for (unsigned i=0;i<4;++i) {
    auto p=scene.position[i];
    assert(p.known && scene.hit(p.x,p.y-22)==int(i));
  }
  assert(scene.hit(-100,-100)==-1 && scene.hit(319,239)==-1);
  const int oldX=scene.position[1].x, oldY=scene.position[1].y;
  scene.prepare(360,leaders,160,187,2);
  assert(abs(scene.position[1].x-oldX)<=2 && abs(scene.position[1].y-oldY)<=2);
  leaders[1].activity=Activity::Warleading; leaders[1].progress=63;
  leaders[2].slot=-1;
  leaders[3].activity=Activity::WarRecovery; leaders[3].progress=200;
  for (int i=0;i<25;++i) scene.prepare(400+i*120,leaders,160,187,2);
  assert(scene.position[1].x==circleCamp::Scene::stationX(1));
  assert(scene.position[1].y==circleCamp::Scene::stationY(1));
  assert(scene.hit(scene.position[2].x,scene.position[2].y-14)==2);
  assert(scene.present(0) && !scene.present(2) && !scene.present(4));
  for (int y=-1;y<=240;++y) {
    uint16_t row[322]; std::fill_n(row,322,0xabcd);
    scene.paint(row+1,y,sprites);
    assert(row[0]==0xabcd && row[321]==0xabcd);
  }
  scene.paint(nullptr,50,sprites);
  // Null sprite pointers are safe while private art is unavailable.
  uint16_t row[322]; std::fill_n(row,322,0xabcd);
  scene.paint(row+1,140,nullptr);
  assert(row[0]==0xabcd && row[321]==0xabcd);
  leaders[1].activity=leaders[3].activity=Activity::Idle;
  leaders[1].progress=leaders[3].progress=0; leaders[2].slot=2;
}
}
int main() {
  std::fill_n(art,36*38,circleCamp::transparent);
  art[20*36+18]=0x1234;
  checks();
}
