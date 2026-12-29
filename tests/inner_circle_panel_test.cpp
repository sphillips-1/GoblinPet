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

// This fixture exercises the panel renderer only. The shared drawing helpers
// include combat scene functions, which gcov builds may emit even when unused.
void dungeonParty::Formation::draw(uint16_t *,int,int,bool,bool) const {}
void dungeonParty::Formation::strikes(uint16_t *,int,uint32_t,int) const {}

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
