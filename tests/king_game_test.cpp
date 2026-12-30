#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "king_game_view.h"
#include "king_world_view.h"
#include "king_menu_view.h"
#include "king_art_format.h"
#include "activity_ota.h"
#include "chieftain_activation.h"

struct Memory : save_migration::Store {
  std::map<std::string,std::vector<uint8_t>> data;
  save_migration::Read read(const char *key,uint8_t *out,size_t cap,size_t &n) override {
    auto it=data.find(key);
    if(it==data.end()) { n=0; return save_migration::Read::Missing; }
    n=it->second.size();
    if(n>cap) return save_migration::Read::Error;
    memcpy(out,it->second.data(),n);
    return save_migration::Read::Found;
  }
  bool write(const char *key,const uint8_t *p,size_t n) override {
    data[key]={p,p+n};
    return true;
  }
};

int main() {
  auto checkMenuRect=[](kingMenuView::Rect r) {
    assert(kingGameView::nativeVisible(r.x,r.y));
    assert(kingGameView::nativeVisible(r.x+r.w-1,r.y));
    assert(kingGameView::nativeVisible(r.x,r.y+r.h-1));
    assert(kingGameView::nativeVisible(r.x+r.w-1,r.y+r.h-1));
    assert(r.contains(r.x+r.w/2,r.y+r.h/2));
  };
  for (int i=0;i<4;++i) checkMenuRect(kingMenuView::circleAction(i));
  checkMenuRect(kingMenuView::back());
  checkMenuRect(kingMenuView::previous());
  checkMenuRect(kingMenuView::next());
  for (int n=1;n<=3;++n) for (int i=0;i<n;++i) checkMenuRect(kingMenuView::tribeAction(i,n));
  assert(kingMenuView::tribePages("")==1);
  assert(kingMenuView::tribePages("Tribe\nA")==1);
  assert(kingMenuView::tribePages("Tribe\nA\nB\nC")==1);
  assert(kingMenuView::tribePages("Tribe\nA\nB\nC\nD")==2);
  assert(kingMenuView::tribePages("Tribe\n1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15")==5);
  const auto line=kingMenuView::lineAt("Tribe\nGoblin one\nGoblin two",2);
  assert(line.length==10 && std::string(line.text,line.length)=="Goblin two");
  assert(!kingMenuView::lineAt("Tribe\nA",2).text);
  for (int i=0;i<3;++i) {
    const auto &r=kingWorldView::actions[i];
    assert(kingGameView::nativeVisible(r.x,r.y));
    assert(kingGameView::nativeVisible(r.x+r.w-1,r.y+r.h-1));
    assert(kingGameView::nativeVisible(r.x+r.w-1,r.y));
    assert(kingGameView::nativeVisible(r.x,r.y+r.h-1));
    assert(kingWorldView::actionAt(r.x+r.w/2,r.y+r.h/2)==i);
  }
  assert(kingWorldView::actionAt(0,0)==-1);
  {
    using namespace kingArtFormat;
    const uint8_t header[headerSize]={'G','K','A','1',28,0,24,0,6,0,23,0,24,0,14,0,180,0,0,0,0,0,0,0};
    uint8_t invalid[headerSize];
    memcpy(invalid,header,headerSize);
    assert(validHeader(header,headerSize+payloadSize));
    assert(!validHeader(header,headerSize+payloadSize-1));
    for(unsigned i=0;i<20;++i) {
      memcpy(invalid,header,headerSize);
      invalid[i]^=1;
      assert(!validHeader(invalid,headerSize+payloadSize));
    }
    const uint8_t sample[]={'1','2','3','4','5','6','7','8','9'};
    assert((crcUpdate(0xffffffffu,sample,sizeof sample)^0xffffffffu)==0xcbf43926u);
    assert(crcUpdate(crcUpdate(0xffffffffu,sample,4),sample+4,5)==
           crcUpdate(0xffffffffu,sample,sizeof sample));
  }
  using namespace kingGameView;
  PresentLatch latch;
  assert(!latch.take(false));
  assert(latch.take(true) && !latch.take(true));
  latch.request(); latch.request();
  assert(!latch.take(false));
  assert(latch.take(true) && !latch.take(true));
  assert(!visible(0,0) && visible(160,0) && visible(0,160));
  assert(!visible(-1,160) && !visible(320,160));
  assert(campIndex(160,0)==headerRow*size+160);
  assert(campIndex(160,sceneTop)==160);
  assert(campIndex(160,sceneBottom)==sceneBottom*size+160);
  bool used[size*size]{};
  for(int v=0;v<size;v++) for(int u=0;u<size;u++) {
    int i=campIndex(u,v);
    if (!visible(u,v)) { assert(i<0); continue; }
    assert(i>=0 && i<size*size && !used[i]);
    used[i]=true;
    int gx,gy;
    bool in=legacyPoint(u,v,gx,gy);
    const int half=legacyHalfWidth(v);
    assert(in==(half && u>=size/2-half && u<size/2+half));
    if(in) assert(gx>=0 && gx<legacyWidth && gy>=0 && gy<legacyHeight);
  }
  for(int n=1;n<=3;n++) for(int i=0;i<n;i++) {
    Rect r=action(i,n);
    for(int v=r.y;v<r.y+r.h;v++) for(int u=r.x;u<r.x+r.w;u++) {
      assert(visible(u,v) && r.contains(u,v));
      for(int j=0;j<n;j++) if(j!=i) assert(!action(j,n).contains(u,v));
    }
  }
  for(int i=0;i<3;i++) {
    Rect r=navigation(i);
    for(int v=r.y;v<r.y+r.h;v++) for(int u=r.x;u<r.x+r.w;u++) {
      assert(visible(u,v) && r.contains(u,v));
      for(int j=0;j<3;j++) if(j!=i) assert(!navigation(j).contains(u,v));
    }
  }
  // The secondary screen's corner Back control remains visible and hittable.
  for(int gy : {3,20,120,199,235}) for(int gx : {4,40,160,280,315}) {
    const int py=insetY+(gy*insetHeight+legacyHeight-1)/legacyHeight;
    const int half=legacyHalfWidth(py);
    const int px=size/2-half+(gx*2*half+legacyWidth-1)/legacyWidth;
    int rx,ry;
    assert(legacyPoint(px,py,rx,ry));
    assert(rx>=gx && rx-gx<=1 && ry>=gy && ry-gy<=1);
  }
  assert(panelIndex(-1,0)<0 && panelIndex(412,0)<0 && panelIndex(0,0)<0);
  int center=panelIndex(206,206);
  assert(center>=159*size+159 && center<=160*size+160);
  assert(panelIndex(100,206)%size>160); // 180-degree orientation
  assert(panelIndex(206,100)/size>160);
  assert(panelNativeIndex(0,0)<0 && panelNativeIndex(412,206)<0);
  assert(nativeSize*nativeSize*2==339488);
  for(int u=0;u<size;++u) {
    assert(logicalAt(nativeEdge(u))==u);
    assert(logicalAt(nativeEdge(u+1)-1)==u);
  }
  for(int y=0;y<nativeSize;++y) for(int x=0;x<nativeSize;++x) {
    int p=panelNativeIndex(x,y);
    if(p>=0) assert(nativeVisible(p%nativeSize,p/nativeSize));
    const int stage=stageIndex(x,y,true);
    if(nativeVisible(x,y)) {
      assert(stage==campIndex(logicalAt(x),logicalAt(y)));
      if(visible(logicalAt(x),logicalAt(y))) assert(stage>=0 && stage<size*size);
      else assert(stage<0);
    } else assert(stage<0);
  }
  assert(panelNativeIndex(100,206)%nativeSize>nativeSize/2);
  assert(panelNativeIndex(206,100)/nativeSize>nativeSize/2);
  // Cached scanlines must reproduce the calibrated transform at every pixel.
  for(int y=0;y<nativeSize;++y) {
    const auto p=panelRow(y);
    int u=p.u,v=p.v;
    for(int x=0;x<nativeSize;++x) {
      int index=-1;
      if(x>=p.first && x<p.end) {
        assert((u>>17)>=0 && (u>>17)<nativeSize && (v>>17)>=0 && (v>>17)<nativeSize);
        if(p.contains(x)) index=p.index(u,v);
        u+=panelUStep; v+=panelVStep;
      }
      assert(index==panelNativeIndex(x,y));
    }
    for(bool camp : {false,true}) {
      const auto r=stageRow(y,camp);
      int gx=0,remainder=0;
      if(!camp && r.first<r.end) {
        int n=(logicalAt(r.first)-r.left)*legacyWidth;
        gx=n/r.span; remainder=n%r.span;
      }
      for(int x=0;x<nativeSize;++x) {
        int index=-1;
        if(x>=r.first && x<r.end) {
          index=r.sourceY*size+(camp ? logicalAt(x) : gx);
          if(!camp && x+1<r.end) {
            remainder+=(logicalAt(x+1)-logicalAt(x))*legacyWidth;
            while(remainder>=r.span) { remainder-=r.span; ++gx; }
          }
        }
        assert(index==stageIndex(x,y,camp));
      }
    }
  }
  // Every native control center is reachable through the calibrated panel.
  for(int n=1;n<=3;n++) for(int i=0;i<n;i++) {
    Rect r=action(i,n);
    bool reached=false;
    for(int py=0;py<412;py++) for(int px=0;px<412;px++) {
      int p=panelIndex(px,py);
      if(p>=0 && r.contains(p%size,p/size)) reached=true;
    }
    assert(reached);
    const auto nr=nativeRect(r);
    assert(nr.contains(nr.x,nr.y));
    assert(nr.contains(nr.x+nr.w-1,nr.y+nr.h-1));
    assert(!nr.contains(nr.x+nr.w,nr.y));
    reached=false;
    for(int py=0;py<nativeSize;py++) for(int px=0;px<nativeSize;px++) {
      int p=panelNativeIndex(px,py);
      if(p>=0 && nr.contains(p%nativeSize,p/nativeSize)) reached=true;
    }
    assert(reached);
  }
  for(int i=0;i<3;++i) {
    const auto nr=nativeRect(navigation(i));
    bool reached=false;
    for(int py=0;py<nativeSize;py++) for(int px=0;px<nativeSize;px++) {
      int p=panelNativeIndex(px,py);
      if(p>=0 && nr.contains(p%nativeSize,p/nativeSize)) reached=true;
    }
    assert(reached);
  }
  Memory db;
  tribe::Save save;
  int bank=-1;
  assert(chief_activation::loadLegacy(db,3,save,bank,true));
  assert(save.leader==3 && save.valid(3) && !save.valid(1) && !save.valid(2));
  assert(!chief_activation::loadLegacy(db,1,save,bank,false));
  assert(chief_activation::loadLegacy(db,3,save,bank,false));
  danger::Event event; event.finish();
  assert(save.depart(0));
  save.checksum=save.digest();
  assert(activity_ota::checkpoint(db,save,event,300,100,100));
  activity_ota::Elapsed elapsed;
  assert(activity_ota::restore(db,save,event,elapsed)==activity_ota::Restore::Restored);
  assert(elapsed.journey==200);
}
