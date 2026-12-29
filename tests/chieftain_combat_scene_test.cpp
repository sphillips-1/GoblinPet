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

#include "chieftain_combat_scene.h"

namespace {
uint16_t scouts[18][4][36*38];
// Deliberately original geometric fixtures, not copies of licensed art.
// Face, ears, tunic, arms and weapon give a useful silhouette/readability
// check while actual device art remains in the private build boundary.
void figure(uint16_t *pixels,int width,int height,int idleH,int feet,int cx,
            bool cat,int motion,uint16_t tunic,bool leader=false) {
  std::fill_n(pixels,width*height,petTransparent);
  const uint16_t skin=cat?0x64ee:0x85c9, dark=0x21c5, edge=0x2946;
  auto plot=[&](int x,int y,uint16_t c){
    int px=cx+x*idleH/20, py=feet-y*idleH/20;
    if (px>=0 && px<width && py>=0 && py<height) pixels[py*width+px]=c;
  };
  for(int y=1;y<=19;++y) for(int x=-12;x<=12;++x) {
    int a=std::abs(x);
    if(y>=13 && y<=17 && a<=5) plot(x,y,skin);
    if(y>=15 && y<=16 && a>=5 && a<=8) plot(x,y,skin);
    if(y==17 && a<=3) plot(x,y,dark);
    if(y==15 && a==2) plot(x,y,0xffdf);
    if(y>=5 && y<=12 && a<=4) plot(x,y,tunic);
    if(y>=8 && y<=11 && a>=5 && a<=7) plot(x,y,skin);
    if(y>=1 && y<=5 && a>=1 && a<=3 && (motion%2==0 || x>0 || y>2)) plot(x,y,edge);
    if(y>=4 && y<=15 && x==9+motion%2) plot(x,y,0xc618);
    if(y==6 && x>=7 && x<=11) plot(x,y,0xdd40);
    if(cat && leader && y>=17 && y<=19 && a<=4) plot(x,y,0x867d);
    if(!cat && leader && y>=18 && y<=19 && a<=3) plot(x,y,0x9225);
  }
}
void ppm(const char *file,const std::vector<uint16_t> &image) {
  FILE *out=fopen(file,"wb"); assert(out);
  fprintf(out,"P6\n320 240\n255\n");
  for(uint16_t c:image) {
    unsigned char rgb[]={uint8_t((c>>11)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};
    fwrite(rgb,1,3,out);
  }
  fclose(out);
}
}
int main(int argc,char **argv) {
  for (int id=0;id<18;++id) {
    for(int step=0;step<4;++step)
      figure(scouts[id][step],36,38,20,34,18,false,step,
             id%3==0?0x6c1f:id%3==1?0xa2c7:0x73a9);
    clearing::clips[id]={scouts[id],4};
  }
  for (bool cat:{false,true}) for (bool group:{false,true}) {
    const int w=cat?62:37, h=cat?48:29, ih=20, feet=cat?39:25, cx=w/2;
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
        chiefScene::paint(row+1,y,frame,party,sprite.data(),w,h,ih,feet,cx,cat?"IRIWICK":"PIPMERE");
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
