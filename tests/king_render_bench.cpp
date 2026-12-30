// Host-only timing of the coordinate mapping and RGB565 copy.
// Compile with optimization. This excludes glyphs, SPI and device PSRAM.
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <vector>
#include "king_game_view.h"

int main() {
  using namespace kingGameView;
  using Clock=std::chrono::steady_clock;
  std::vector<unsigned short> stage(size*size), native(nativeSize*nativeSize),
                              panel(nativeSize*nativeSize);
  for(unsigned i=0;i<stage.size();++i) stage[i]=i;
  constexpr int frames=100;
  volatile unsigned checksum=0;
  std::vector<PanelRow> panelRows(nativeSize);
  std::vector<StageRow> stageRows[2]={std::vector<StageRow>(nativeSize),
                                      std::vector<StageRow>(nativeSize)};
  for(int y=0;y<nativeSize;++y) {
    panelRows[y]=panelRow(y);
    for(int c=0;c<2;++c) stageRows[c][y]=stageRow(y,c);
  }
  for(bool camp : {false,true}) for(bool cached : {false,true}) {
    std::fill(native.begin(),native.end(),0);
    auto start=Clock::now();
    for(int frame=0;frame<frames;++frame) {
      if(!cached) {
        for(int y=0;y<nativeSize;++y) for(int x=0;x<nativeSize;++x) {
          int i=stageIndex(x,y,camp);
          native[y*nativeSize+x]=i>=0 ? stage[i] : 0;
        }
        for(int y=0;y<nativeSize;++y) for(int x=0;x<nativeSize;++x) {
          int i=panelNativeIndex(x,y);
          panel[y*nativeSize+x]=i>=0 ? native[i] : 0;
        }
      } else {
        for(int y=0;y<nativeSize;++y) {
          const auto &r=stageRows[camp][y];
          auto *dst=native.data()+y*nativeSize;
          if(r.first==r.end) continue;
          const auto *src=stage.data()+r.sourceY*size;
          if(camp) for(int x=r.first;x<r.end;++x) dst[x]=src[logicalAt(x)];
          else {
            int n=(logicalAt(r.first)-r.left)*legacyWidth;
            int gx=n/r.span, rem=n%r.span;
            for(int x=r.first;x<r.end;++x) {
              dst[x]=src[gx];
              if(x+1<r.end) {
                rem+=(logicalAt(x+1)-logicalAt(x))*legacyWidth;
                while(rem>=r.span) { rem-=r.span; ++gx; }
              }
            }
          }
        }
        for(int y=0;y<nativeSize;++y) {
          const auto &r=panelRows[y];
          auto *dst=panel.data()+y*nativeSize;
          std::fill_n(dst,nativeSize,0);
          int u=r.u,v=r.v;
          for(int x=r.first;x<r.end;++x,u+=panelUStep,v+=panelVStep)
            dst[x]=native[r.index(u,v)];
          unsigned a=r.firstHoles,b=r.lastHoles;
          while(a) { dst[r.first+__builtin_ctz(a)]=0; a&=a-1; }
          while(b) { dst[r.end-1-__builtin_ctz(b)]=0; b&=b-1; }
        }
      }
      checksum+=panel[(frame*997)%panel.size()];
    }
    double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    std::printf("%s %s mapping and copy: %.3f ms/frame (host)\n",
                camp ? "camp" : "secondary",cached ? "cached" : "original",ms/frames);
  }
  return checksum==0xffffffffu;
}
