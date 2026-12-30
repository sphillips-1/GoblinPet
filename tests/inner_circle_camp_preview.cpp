#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

using std::abs;
constexpr int displayWidth=320;
constexpr uint16_t petTransparent=0xf81f;
int min(int a,int b){return a<b?a:b;}
int max(int a,int b){return a>b?a:b;}
int constrain(int x,int a,int b){return x<a?a:x>b?b:x;}
#include "local_tribe.h"
namespace localCamp { tribe::Save game; bool blocked=false; }
#include "clearing.h"
#include "camp_scene.h"
#include "chieftain_sprite.h"
#include "inner_circle_camp.h"
#include "inner_circle_panel.h"
#include "dungeon_party.h"
#include "anim5_projectiles.h"
#include "chieftain_panel.h"
// File/PSRAM adapters are unused by parse(), which reads the private bank
// directly from the caller-owned host buffer.
struct File { size_t read(uint8_t *,size_t) { return 0; } };
void *ps_malloc(size_t n) { return std::malloc(n); }
#include "art_animation.h"

namespace {
#include "camp_preview_fixture.h"
using inner_circle::Archetype;
using chieftain::Activity;
uint16_t synthetic[18][4][36*38], pets[2][62*48];
circleCamp::Leader leaders[4]={
  {0,Archetype::Melee,Activity::Idle,0},
  {1,Archetype::Ranged,Activity::Idle,0},
  {2,Archetype::Stealth,Activity::Idle,0},
  {3,Archetype::Magic,Activity::Idle,0}
};
const uint16_t *sprites[4]={};
std::vector<uint8_t> readFile(const char *path) {
  std::ifstream in(path,std::ios::binary);
  assert(in);
  return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
void syntheticArt() {
  setupCamp();
  for (int id=0;id<18;++id) {
    for (int step=0;step<4;++step)
      figure(synthetic[id][step],36,38,20,34,18,false,step,
             uint16_t(0x3600+id*0x410));
    clearing::clips[id]={synthetic[id],4};
  }
  figure(pets[0],37,29,20,24,18,false,0,0x9a88,true);
  figure(pets[1],62,48,20,38,24,true,0,0x2ad6,true);
  sprites[1]=synthetic[0][0]; sprites[2]=synthetic[3][0]; sprites[3]=synthetic[8][0];
}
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
  assert(circleCamp::statusIcon(Status::Ready)==-1);
  for (Status s : {Status::Training,Status::Mentoring,Status::Battle,Status::Recovery})
    assert(circleCamp::statusIcon(s)>=5);

  circleCamp::Scene scene;
  scene.prepare(0,leaders,160,187,4);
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
  leaders[1].activity=Activity::Idle; leaders[1].progress=0; leaders[2].slot=2;
}
void preview(const char *out, const uint16_t *ant, const uint16_t *cat) {
  for (unsigned seat=0;seat<2;++seat) for (unsigned sample=0;sample<4;++sample) {
    localCamp::game.leader=seat+1;
    for (int i=0;i<12;++i) localCamp::game.scouts[i]=40+i%18;
    life::light=sample==3?2:0; life::hour=sample==3?22:12;
    life::season=0; life::event=0; life::frame=sample*13;
    leaders[0].activity=sample==2?Activity::Duel:Activity::Idle;
    leaders[1].activity=sample==1?Activity::Training:Activity::Idle;
    leaders[1].patrol=sample==3;
    leaders[1].progress=65;
    leaders[2].activity=sample==2?Activity::WarRecovery:Activity::Idle;
    leaders[2].progress=40;
    leaders[3].slot=sample==3?-1:3;
    circleCamp::Scene scene;
    int cx=160,cy=187;
    clearing::prepare(10000+sample*120,false,leaders[0].activity!=Activity::Idle,false,
      [](int slot){return slot>3;},true,sample==3?2:3);
    clearing::walk(cx,cy,-1,false);
    scene.prepare(10000+sample*120,leaders,cx,cy,4,true);
    const int w=seat?62:37,h=seat?48:29, feet=seat?39:25,anchor=seat?24:18;
    const uint16_t *art=seat?cat:ant;
    std::vector<uint16_t> image;
    for(int y=0;y<240;++y) {
      uint16_t row[322]{}; row[0]=row[321]=0xabcd;
      if (y<196) {
        life::landscape(row+1,y);
        if (sample==3) {
          circleCamp::campTrophies(row+1,y,7);
          circleCamp::campShield(row+1,y,75);
        }
        {
          chiefVisual::Sprite chief(art,w,h,20,feet,anchor,scene.position[0].x,scene.position[0].y,42,
                                    chieftain::Equipment::Gold);
          if (leaders[0].activity==Activity::Idle) chief.paint(row+1,y);
          else {
            uint16_t before[320]; std::copy_n(row+1,320,before);
            chief.paint(row+1,y);
            for (int x=0;x<320;++x) if (row[x+1]!=before[x])
              row[x+1]=uint16_t(((row[x+1]&0xf7de)>>1)|0x2104);
          }
        }
        clearing::paint(row+1,y);
        scene.paint(row+1,y,sprites);
        life::effects(row+1,y);
      } else {
        for (int x=0;x<320;++x) row[x+1]=pixelUi::background;
        pixelUi::rect(row+1,y,4,196,152,40,pixelUi::border);
        pixelUi::rect(row+1,y,5,197,150,38,0x2149);
        pixelUi::text(row+1,y,80,209,"CIRCLE",pixelUi::white,2);
        pixelUi::rect(row+1,y,164,196,152,40,pixelUi::border);
        pixelUi::rect(row+1,y,165,197,150,38,0x2149);
        pixelUi::text(row+1,y,240,209,"TRIBE",pixelUi::white,2);
      }
      assert(row[0]==0xabcd && row[321]==0xabcd);
      image.insert(image.end(),row+1,row+321);
    }
    std::string file=std::string(out)+"/"+(seat?"cat":"ant")+"-inner-circle-"+std::to_string(sample)+".ppm";
    ppm(file.c_str(),image);
  }
  // The Manage screen uses the same panel, portrait and chief compositor as
  // the LCD. Samples include ready, training, mentoring and battle states.
  static const char *hints[]={"READY","TRAINING","MENTORING","BATTLE"};
  static const char *positions[]={"CHIEF","LIEUTENANT 1","LIEUTENANT 2","LIEUTENANT 3"};
  for (unsigned seat=0;seat<2;++seat) for (unsigned pos=0;pos<4;++pos) {
    inner_circle_panel::Frame frame{};
    frame.title="LEADER ACTIVITIES"; frame.detail=positions[pos];
    frame.hint=hints[pos]; frame.role=leaders[pos].role;
    if (!pos) {
      frame.count=4; frame.labels[0]="TRAIN"; frame.labels[1]="MENTOR";
      frame.labels[2]="FIGHT"; frame.labels[3]="MORE";
    } else {
      frame.count=2; frame.labels[0]=pos==3?"VIEW FIGHT":"CANCEL"; frame.labels[1]="MORE";
    }
    const uint16_t *scout=nullptr;
    if (pos) {
      const int id=circleCamp::roleScoutId(frame.role,40);
      const auto &clip=clearing::clips[id-40];
      if (clip.frames && clip.count>0) scout=clip.frames[pos%clip.count];
    }
    const uint16_t *art=seat?cat:ant;
    chiefVisual::Sprite chief(art,seat?62:37,seat?48:29,20,seat?39:25,
                              seat?24:18,74,119,48,chieftain::Equipment::Gold);
    const inner_circle_panel::Portrait portrait(scout);
    std::vector<uint16_t> image;
    for (int y=0;y<240;++y) {
      uint16_t row[322]{}; row[0]=row[321]=0xabcd;
      inner_circle_panel::paint(row+1,y,frame);
      portrait.paint(row+1,y);
      if (!pos && y>=60 && y<122) {
        chief.paint(row+1,y,42,106);
        circleCamp::chiefWeapon(row+1,y,74,119,frame.role);
      }
      if (pos) {
        chiefPanel::bar(row+1,y,15,190,118,65,0x6e67);
        pixelUi::text(row+1,y,74,208,"2:35",pixelUi::white,2);
      }
      assert(row[0]==0xabcd && row[321]==0xabcd);
      image.insert(image.end(),row+1,row+321);
    }
    const std::string file=std::string(out)+"/"+(seat?"cat":"ant")+"-leader-panel-"+std::to_string(pos)+".ppm";
    ppm(file.c_str(),image);
  }
}
}
int main(int argc,char **argv) {
  syntheticArt(); checks();
  if (argc==3 && !strcmp(argv[1],"--preview")) preview(argv[2],pets[0],pets[1]);
  else if (argc==5 && !strcmp(argv[1],"--private")) {
    auto pack=readFile(argv[3]), tiles=readFile(argv[4]);
    assert(pack.size()>288 && !memcmp(pack.data(),"GVA1",4));
    uint32_t size; memcpy(&size,pack.data()+8,4);
    assert(size<=pack.size()-288 && tiles.size()==sizeof life::art::data);
    artAnimation::Cache cache{};
    assert(artAnimation::parse(pack.data()+288,size,cache));
    memcpy(life::art::data,tiles.data(),tiles.size());
    for (int id=0;id<18;++id)
      clearing::clips[id]={reinterpret_cast<const uint16_t (*)[36*38]>(cache.walk[id].pixels),cache.walk[id].frames};
    for (unsigned i=1;i<4;++i) {
      const int id=circleCamp::roleScoutId(leaders[i].role,40);
      sprites[i]=cache.walk[id-40].pixels;
    }
    preview(argv[2],cache.ant,cache.cat);
  } else if (argc!=1) {
    fprintf(stderr,"Usage inner_circle_camp [--preview OUT | --private OUT GVA TILES]\n"); return 2;
  }
}
