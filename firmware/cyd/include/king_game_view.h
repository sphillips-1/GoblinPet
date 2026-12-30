#pragma once
#include <stdint.h>

namespace kingGameView {
// The game draws a 320x240 scene into the first 196 rows during camp.
// The remaining rows hold the round header and controls at native scale.
constexpr int size=320, sceneTop=40, sceneBottom=236, headerRow=196;
constexpr int legacyWidth=320, legacyHeight=240;
constexpr int insetWidth=288, insetHeight=216;
constexpr int insetX=(size-insetWidth)/2, insetY=(size-insetHeight)/2;
inline bool visible(int x,int y) {
  if (unsigned(x)>=size || unsigned(y)>=size) return false;
  const int dx=2*x+1-size, dy=2*y+1-size;
  return dx*dx+dy*dy<=size*size;
}
inline int campIndex(int x,int y) {
  if (!visible(x,y)) return -1;
  if (y<sceneTop) return (headerRow+y)*size+x;
  if (y<sceneBottom) return (y-sceneTop)*size+x;
  return y*size+x;
}
// Secondary screens retain their shared layout. Limit each row to the
// visible circle so corner controls such as Back remain reachable.
inline int legacyHalfWidth(int y) {
  struct Widths {
    int half[insetHeight];
    Widths() {
      for(int row=0;row<insetHeight;++row) {
        int h=insetWidth/2;
        while(h>0 && !visible(size/2-h,insetY+row)) --h;
        half[row]=h;
      }
    }
  };
  static const Widths widths;
  return y>=insetY && y<insetY+insetHeight ? widths.half[y-insetY] : 0;
}
inline bool legacyPoint(int x,int y,int &gx,int &gy) {
  const int half=legacyHalfWidth(y);
  if (!visible(x,y) || !half || x<size/2-half || x>=size/2+half) return false;
  gx=(x-(size/2-half))*legacyWidth/(2*half);
  gy=(y-insetY)*legacyHeight/insetHeight;
  return true;
}
inline int legacyIndex(int x,int y) {
  int gx,gy;
  return legacyPoint(x,y,gx,gy) ? gy*legacyWidth+gx : -1;
}
struct Rect {
  int x,y,w,h;
  bool contains(int px,int py) const {
    return visible(px,py) && px>=x && px<x+w && py>=y && py<y+h;
  }
};
inline Rect action(int i,int count) {
  if (count==1) return {86,242,148,34};
  if (count==3) return {52+74*i,242,68,34};
  return {58+108*i,242,96,34};
}
inline Rect navigation(int i) {
  return {94+45*i,280,42,26};
}
// Upright native pixels. Presentation and touch share the calibrated transform.
constexpr int nativeSize=412;
struct PresentLatch {
  bool pending=true;
  void request() { pending=true; }
  bool take(bool enabled) {
    if(!enabled || !pending) return false;
    pending=false;
    return true;
  }
};
constexpr int panelCos=65446, panelSin=3430;
constexpr int panelUStep=-2*panelCos, panelVStep=-2*panelSin;
inline bool nativeVisible(int x,int y) {
  if(unsigned(x)>=nativeSize || unsigned(y)>=nativeSize) return false;
  const int dx=2*x+1-nativeSize, dy=2*y+1-nativeSize;
  return dx*dx+dy*dy<=nativeSize*nativeSize;
}
inline int panelNativeIndex(int x,int y) {
  if(unsigned(x)>=nativeSize || unsigned(y)>=nativeSize) return -1;
  constexpr int c=panelCos, s=panelSin;
  const int dx=nativeSize-1-2*x, dy=nativeSize-1-2*y;
  const int u=((nativeSize<<16)+c*dx-s*dy)>>17;
  const int v=((nativeSize<<16)+s*dx+c*dy)>>17;
  return nativeVisible(u,v) ? v*nativeSize+u : -1;
}
// The calibrated transform is affine. Cache each row's valid span and
// fixed-point origin so the display loop only needs additions and shifts.
struct PanelRow {
  int16_t first,end;
  int32_t u,v;
  uint16_t firstHoles,lastHoles;
  int index(int uq,int vq) const {
    return (vq>>17)*nativeSize+(uq>>17);
  }
  bool contains(int x) const {
    if(x<first || x>=end) return false;
    if(x-first<16 && (firstHoles & (1u<<(x-first)))) return false;
    if(end-1-x<16 && (lastHoles & (1u<<(end-1-x)))) return false;
    return true;
  }
};
inline PanelRow panelRow(int y) {
  int first=0, end=nativeSize;
  while(first<end && panelNativeIndex(first,y)<0) ++first;
  while(end>first && panelNativeIndex(end-1,y)<0) --end;
  const int dx=nativeSize-1-2*first, dy=nativeSize-1-2*y;
  uint16_t a=0,b=0;
  // Rounding at the circle edge can leave isolated clipped pixels.
  for(int i=0;i<16 && first+i<end;++i) {
    if(panelNativeIndex(first+i,y)<0) a|=uint16_t(1u<<i);
    if(panelNativeIndex(end-1-i,y)<0) b|=uint16_t(1u<<i);
  }
  return {int16_t(first),int16_t(end),(nativeSize<<16)+panelCos*dx-panelSin*dy,
                    (nativeSize<<16)+panelSin*dx+panelCos*dy,a,b};
}
inline int nativeEdge(int logical) { return (logical*nativeSize+size-1)/size; }
inline int logicalAt(int native) { return native*size/nativeSize; }
inline int stageIndex(int x,int y,bool camp) {
  if(!nativeVisible(x,y)) return -1;
  const int u=logicalAt(x), v=logicalAt(y);
  return camp ? campIndex(u,v) : legacyIndex(u,v);
}
struct StageRow {
  int16_t first,end,sourceY,left,span;
  StageRow()=default;
  StageRow(int a,int b,int y,int l,int s):first(a),end(b),sourceY(y),left(l),span(s) {}
};
inline StageRow stageRow(int y,bool camp) {
  int first=0,end=nativeSize;
  while(first<end && stageIndex(first,y,camp)<0) ++first;
  while(end>first && stageIndex(end-1,y,camp)<0) --end;
  if(first==end) return {first,end,0,0,1};
  const int half=legacyHalfWidth(logicalAt(y));
  return {first,end,stageIndex(first,y,camp)/size,size/2-half,2*half};
}
inline int panelIndex(int x,int y) {
  const int p=panelNativeIndex(x,y);
  if(p<0) return -1;
  const int u=logicalAt(p%nativeSize), v=logicalAt(p/nativeSize);
  return visible(u,v) ? v*size+u : -1;
}
struct NativeRect {
  int x,y,w,h;
  bool contains(int px,int py) const {
    return nativeVisible(px,py) && px>=x && px<x+w && py>=y && py<y+h;
  }
};
inline NativeRect nativeRect(Rect r) {
  return {nativeEdge(r.x),nativeEdge(r.y),nativeEdge(r.x+r.w)-nativeEdge(r.x),
          nativeEdge(r.y+r.h)-nativeEdge(r.y)};
}
}
