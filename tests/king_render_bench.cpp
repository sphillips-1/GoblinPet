// Host-only timing of the coordinate mapping and RGB565 copy.
// Compile with optimization. This excludes glyphs, SPI and device PSRAM.
#include <chrono>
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
  for(bool camp : {false,true}) {
    auto start=Clock::now();
    for(int frame=0;frame<frames;++frame) {
      for(int y=0;y<nativeSize;++y) for(int x=0;x<nativeSize;++x) {
        int i=stageIndex(x,y,camp);
        native[y*nativeSize+x]=i>=0 ? stage[i] : 0;
      }
      for(int y=0;y<nativeSize;++y) for(int x=0;x<nativeSize;++x) {
        int i=panelNativeIndex(x,y);
        panel[y*nativeSize+x]=i>=0 ? native[i] : 0;
      }
      checksum+=panel[(frame*997)%panel.size()];
    }
    double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    std::printf("%s mapping and copy: %.3f ms/frame (host)\n",
                camp ? "camp" : "secondary",ms/frames);
  }
  return checksum==0xffffffffu;
}
