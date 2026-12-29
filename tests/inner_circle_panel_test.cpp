#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using std::abs;
using std::min;
using std::max;
#include "inner_circle_panel.h"

int main(int argc, char **argv) {
  using namespace inner_circle_panel;
  using A=Archetype;
  for(unsigned count=0;count<=4;++count) {
    for(unsigned i=0;i<=count;++i) {
      Rect r=action(int(i),count);
      assert(r.x>=0 && r.y>=0 && r.x+r.w<=320 && r.y+r.h<=240);
      assert(hit(r.x,r.y,count)==int(i));
      assert(hit(r.x+r.w-1,r.y+r.h-1,count)==int(i));
      assert(hit(r.x+r.w,r.y,count)==-1);
      assert(hit(r.x,r.y+r.h,count)==-1);
    }
    assert(hit(-1,0,count)==-1 && hit(320,240,count)==-1);
    assert(action(-1,count).w==0 && action(int(count)+1,count).w==0);
  }
  assert(hit(4,3,5)==-1 && action(0,5).w==0);
  assert(std::strcmp(roleName(A::Melee),"MELEE")==0);
  assert(std::strcmp(roleName(A::Ranged),"RANGED")==0);
  assert(std::strcmp(roleName(A::Stealth),"STEALTH")==0);
  assert(std::strcmp(roleName(A::Magic),"MAGIC")==0);
  assert(std::strcmp(roleName(A(255)),"UNCHOSEN")==0);

  // Guard words detect any scanline overflow. Test every row and all role
  // icons, including null/long labels and invalid counts and roles.
  uint16_t buf[322];
  Frame f;
  f.title="CHOOSE AN INNER CIRCLE LEADER WITH A VERY LONG NAME";
  f.detail="A LONG DETAIL THAT MUST STAY INSIDE THE CARD";
  f.hint=nullptr;
  f.labels[0]="A LONG ACTION LABEL THAT MUST BE CLIPPED";
  f.labels[1]="TRAIN"; f.labels[2]="MENTOR"; f.labels[3]="CONFIRM";
  f.count=4;
  for(unsigned role=0;role<=5;++role) {
    f.role=A(role);
    for(int y=-1;y<=240;++y) {
      std::fill_n(buf,322,uint16_t(0xdead));
      paint(buf+1,y,f);
      assert(buf[0]==0xdead && buf[321]==0xdead);
      if(y<0 || y>=240) assert(buf[1]==0xdead && buf[320]==0xdead);
    }
  }
  f.count=5; paint(buf+1,100,f); paint(nullptr,0,f);
  // Crop transparent padding once, then sample the fitted portrait safely.
  uint16_t sprite[36*38];
  std::fill_n(sprite,36*38,uint16_t(0xf81f));
  sprite[10*36+12]=0x1234;
  sprite[20*36+21]=0x5678;
  const Portrait fitted(sprite);
  assert(fitted.sx==12 && fitted.sy==10 && fitted.sw==10 && fitted.sh==11);
  assert(fitted.height==52 && fitted.width>0 && fitted.width<=52);
  for (int y=59;y<=122;++y) {
    std::fill_n(buf,322,uint16_t(0xdead));
    fitted.paint(buf+1,y);
    assert(buf[0]==0xdead && buf[321]==0xdead);
    if (y<60 || y>=122) assert(buf[1]==0xdead);
    if (y==80) assert(buf[1+74]!=0xdead && buf[1+41]==0xdead);
  }
  std::fill_n(buf,322,uint16_t(0xdead));
  Portrait(nullptr).paint(buf+1,80);
  assert(buf[1+74]==pixelUi::background);
  Portrait(nullptr).paint(nullptr,80);
  std::fill_n(sprite,36*38,uint16_t(0xf81f));
  const Portrait empty(sprite);
  assert(!empty.width && !empty.height);
  empty.paint(buf+1,80);
  std::fill_n(sprite,36*38,uint16_t(0x1234));
  const Portrait full(sprite);
  assert(full.sw==36 && full.sh==38 && full.height==52);
  full.paint(buf+1,80);
  assert(buf[1+74]==0x1234);
  // Optional native-resolution previews. The same paint() runs on LCD.
  // Pass a private output prefix as argv[1]; no files are created by default.
  if (argc>1) {
    for(unsigned i=0;i<4;++i) {
      char path[512];
      const int n=std::snprintf(path,sizeof path,"%s-%u.ppm",argv[1],i+1);
      assert(n>0 && size_t(n)<sizeof path);
      std::FILE *out=std::fopen(path,"wb");
      assert(out);
      std::fprintf(out,"P6\n320 240\n255\n");
      Frame preview;
      preview.title="CHOOSE ARCHETYPE";
      preview.detail="PERMANENT CHOICE";
      preview.hint="CHOOSE A ROLE";
      preview.role=A(i+1);
      preview.count=4;
      preview.labels[0]="MELEE"; preview.labels[1]="RANGED";
      preview.labels[2]="STEALTH"; preview.labels[3]="MAGIC";
      uint16_t row[320];
      for(int y=0;y<240;++y) {
        paint(row,y,preview);
        for(auto c:row) {
          std::fputc(((c>>11)&31)*255/31,out);
          std::fputc(((c>>5)&63)*255/63,out);
          std::fputc((c&31)*255/31,out);
        }
      }
      assert(std::fclose(out)==0);
    }
  }
  // The four role icons are visibly distinct in the native raster.
  uint32_t hashes[4]{};
  for(unsigned i=0;i<4;++i) {
    for(int y=68;y<116;++y) {
      std::fill_n(buf,322,uint16_t(0));
      icon(buf+1,y,A(i+1));
      for(int x=1;x<=320;++x) hashes[i]=hashes[i]*33u+buf[x];
    }
    for(unsigned j=0;j<i;++j) assert(hashes[i]!=hashes[j]);
  }
}
