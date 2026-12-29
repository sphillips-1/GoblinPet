#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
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

namespace localCamp { tribe::Save game; bool blocked=false; }
#include "clearing.h"
#include "camp_scene.h"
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

#include "chieftain_combat_scene.h"
#include "chieftain_panel.h"

namespace {
uint16_t scouts[18][4][36*38];
#include "camp_preview_fixture.h"
}
int main(int argc,char **argv) {
  // A lieutenant uses their own stable scout frame in the foreground.
  uint16_t scout[36*38];
  std::fill_n(scout,36*38,petTransparent);
  for (int y=4;y<34;++y) for (int x=10;x<26;++x) scout[y*36+x]=0x1234;
  for (int center : {0,160,319}) for (int h : {42,64}) {
    unsigned visible=0;
    for (int y=0;y<180;++y) {
      uint16_t row[322]; std::fill_n(row,322,0xabcd);
      chiefScene::scoutLeader(row+1,y,scout,center,150,h);
      assert(row[0]==0xabcd && row[321]==0xabcd);
      visible+=std::count(row+1,row+321,0x1234);
      for (int x=1;x<=320;++x) assert(row[x]==0xabcd || row[x]==0x1234);
    }
    assert(visible>0);
  }
  {
    uint16_t row[322]; std::fill_n(row,322,0xabcd);
    chiefScene::scoutLeader(row+1,100,nullptr,160,150,42);
    chiefScene::scoutLeader(row+1,100,scout,160,150,0);
    assert(std::count(row,row+322,0xabcd)==322);
  }
  for (int id=0;id<18;++id) {
    for(int step=0;step<4;++step)
      figure(scouts[id][step],36,38,20,34,18,false,step,
             id%3==0?0x6c1f:id%3==1?0xa2c7:0x73a9);
    clearing::clips[id]={scouts[id],4};
  }
  setupCamp();
  chieftain::State noFollowers;
  chiefPanel::Frame solo(false,noFollowers,0,0,0);
  assert(solo.actions()==4 && !strcmp(solo.label(1),"DUEL") && !strcmp(solo.label(2),"CIRCLE"));
  noFollowers.activity=chieftain::Activity::DuelRecovery;
  chiefPanel::Frame recovering(false,noFollowers,0,30,50);
  assert(recovering.actions()==1 && !strcmp(recovering.label(0),"BACK"));

  for(bool cat:{false,true}) {
    const int w=cat?62:37,h=cat?48:29,ih=20,feet=cat?39:25,cx=cat?24:w/2;
    std::vector<uint16_t> sprite(w*h);
    figure(sprite.data(),w,h,ih,feet-1,cx,cat,0,cat?0x2ad6:0x9a88,true);
    for(int i=0;i<18;++i) localCamp::game.scouts[i]=40+i;
    localCamp::game.leader=cat?2:1;
    // Test directly against the identical shared compositor at multiple scales
    // and moving poses, including on either screen edge.
    for(int step=0;step<4;++step) {
      figure(sprite.data(),w,h,ih,feet-1,cx,cat,step,cat?0x2ad6:0x9a88,true);
      for(int scale:{24,42,64}) {
        chiefVisual::Sprite plain(sprite.data(),w,h,ih,feet,cx,160,150,scale,chieftain::Equipment::Original);
        chiefVisual::Sprite gold(sprite.data(),w,h,ih,feet,cx,160,150,scale,chieftain::Equipment::Gold);
        unsigned additions=0,changed=0;
        for(int y=0;y<196;++y) for(int x=0;x<320;++x) {
          auto orig=plain.pixel(x,y), upgraded=gold.pixel(x,y);
          if(orig!=petTransparent) assert(upgraded!=petTransparent);
          if(orig==petTransparent && upgraded!=petTransparent) {
            assert(y<gold.headY); ++additions;
          }
          if(orig!=upgraded) ++changed;
          if(orig==0xffdf) assert(upgraded==orig); // eyes/face remain visible
        }
        assert(additions>0 && changed>additions);
        for(int x:{0,319}) {
          chiefVisual::Sprite edge(sprite.data(),w,h,ih,feet,cx,x,150,scale,chieftain::Equipment::Gold);
          for(int y=0;y<196;++y) {
            uint16_t row[322]; std::fill_n(row,322,petTransparent);
            edge.paint(row+1,y);
            assert(row[0]==petTransparent && row[321]==petTransparent);
          }
        }
      }
    }
    figure(sprite.data(),w,h,ih,feet-1,cx,cat,0,cat?0x2ad6:0x9a88,true);
    for(unsigned sample=0;sample<8;++sample) {
      chieftain::State state;
      const unsigned counts[]={0,1,4,9,25,25,25,25};
      state.practice=counts[sample];
      state.mentoring=0;
      if(sample==5) state.activity=chieftain::Activity::Training;
      if(sample==6) state.activity=chieftain::Activity::Mentoring;
      if(sample==7) state.activity=chieftain::Activity::WarRecovery;
      chiefPanel::Frame panel(cat,state,18,78,57);
      chiefVisual::Sprite art(sprite.data(),w,h,ih,feet,cx,74,104,
                             std::min(48,132*ih/w),panel.gear);
      for(int i=0;i<panel.actions();++i) {
        auto r=chiefPanel::action(i,panel.actions());
        assert(chiefPanel::hit(r.x+r.w/2,r.y+r.h/2,panel.actions())==i);
        assert(r.x>=0 && r.y>=0 && r.x+r.w<=320 && r.y+r.h<=240);
        for(int j=0;j<i;++j) {
          auto q=chiefPanel::action(j,panel.actions());
          assert(r.x+r.w<=q.x || q.x+q.w<=r.x || r.y+r.h<=q.y || q.y+q.h<=r.y);
        }
      }
      assert(chiefPanel::hit(319,239,panel.actions())==-1);
      std::vector<uint16_t> image;
      for(int y=0;y<240;++y) {
        uint16_t row[322]; row[0]=row[321]=petTransparent;
        chiefPanel::paint(row+1,y,panel,art);
        assert(row[0]==petTransparent && row[321]==petTransparent);
        image.insert(image.end(),row+1,row+321);
      }
      assert(std::count(image.begin(),image.end(),cat?0x2ad6:0x9a88)>10);
      if(sample>=3) assert(std::count(image.begin(),image.end(),chiefVisual::gem)>0);
      if(argc==2) {
        std::string filename=std::string(argv[1])+"/"+(cat?"cat":"ant")+"-chief-"+std::to_string(sample)+".ppm";
        ppm(filename.c_str(),image);
      }
    }
    // Idle camp uses actual landscape, scout and chief compositors and
    // shared active footer. Original geometric tile data, no private art.
    for(unsigned night=0;night<=1;++night) {
      clearing::prepare(14000+night*60000);
      life::light=night?2:0; life::event=0;
      chiefVisual::Sprite camp(sprite.data(),w,h,ih,feet,cx,160,180,42,chieftain::Equipment::Gold);
      std::vector<uint16_t> image;
      for(int y=0;y<240;++y) {
        uint16_t row[322]{}; row[0]=row[321]=petTransparent;
        if(y<196) {
          life::landscape(row+1,y);
          camp.paint(row+1,y);
          clearing::paint(row+1,y);
          life::effects(row+1,y);
        } else chiefPanel::campFooter(row+1,y,chieftain::Activity::Idle);
        assert(row[0]==petTransparent && row[321]==petTransparent);
        image.insert(image.end(),row+1,row+321);
      }
      if(argc==2) {
        std::string filename=std::string(argv[1])+"/"+(cat?"cat":"ant")+(night?"-camp-night.ppm":"-camp-day.ppm");
        ppm(filename.c_str(),image);
      }
    }
  }
  for (bool cat:{false,true}) for (bool group:{false,true}) {
    const int w=cat?62:37, h=cat?48:29, ih=20, feet=cat?39:25, cx=cat?24:w/2;
    std::vector<uint16_t> sprite(w*h);
    figure(sprite.data(),w,h,ih,feet-1,cx,cat,0,cat?0x2ad6:0x9a88,true);
    tribe::Save save;
    for (int i=0;group && i<25;++i)
      save.scouts[i]=i%7==0?40:i%7==1?43:i%7==2?45:42;
    // One missing scout must never be represented in the battle.
    if(group) save.scouts[24]|=tribe::lost;
    dungeonParty::Formation party;
    party.prepare(save); party.spacedCombat=true;
    assert(party.visibleCount()==(group?24:0));
    chieftain::Combat combat=chieftain::rollCombat(group,group?3:2,4,12,6,group?24:0);
    for (int i=0;i<100;++i) party.advance(true,244);
    std::vector<uint16_t> previous;
    for (int sample=0;sample<3;++sample) {
      for(int i=0;i<7;++i) party.advance(true,244);
      // Compose the exact 320x240 scene at early, mid and late phases.
      chiefScene::Frame frame(group,!cat,10200u+sample*700,20u+sample*35,90u-sample*25,combat);
      std::vector<uint16_t> image;
      for(int y=0;y<240;++y) {
        uint16_t row[322]; row[0]=row[321]=0xf81f;
        chiefScene::paint(row+1,y,frame,party,sprite.data(),w,h,ih,feet,cx,cat?"IRIWICK":"PIPMERE",
                          sample==0?chieftain::Equipment::Original:sample==1?chieftain::Equipment::Crown:chieftain::Equipment::Gold);
        assert(row[0]==0xf81f && row[321]==0xf81f);
        image.insert(image.end(),row+1,row+321);
      }
      assert(image.size()==320*240);
      if(sample) assert(image!=previous);
      // The protected leader's distinctive tunic stays visible over every
      // swarm frame; the golden marker and separate two health bars survive.
      uint16_t tunic=cat?0x2ad6:0x9a88;
      assert(std::count(image.begin(),image.end(),tunic)>50);
      assert(std::count(image.begin(),image.end(),chiefScene::gold)>50);
      assert(image[25*320+10]==0x56ab && image[25*320+194]==0xe2c8);
      if(argc==2) {
        std::string filename=std::string(argv[1])+"/"+(cat?"cat":"ant")+
          (group?"-war-":"-duel-")+std::to_string(sample)+".ppm";
        ppm(filename.c_str(),image);
      }
      previous=image;
    }
  }
}
