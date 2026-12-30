#pragma once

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
inline bool nativeVisible(int x,int y) {
  if(unsigned(x)>=nativeSize || unsigned(y)>=nativeSize) return false;
  const int dx=2*x+1-nativeSize, dy=2*y+1-nativeSize;
  return dx*dx+dy*dy<=nativeSize*nativeSize;
}
inline int panelNativeIndex(int x,int y) {
  if(unsigned(x)>=nativeSize || unsigned(y)>=nativeSize) return -1;
  constexpr int c=65446, s=3430;
  const int dx=nativeSize-1-2*x, dy=nativeSize-1-2*y;
  const int u=((nativeSize<<16)+c*dx-s*dy)>>17;
  const int v=((nativeSize<<16)+s*dx+c*dy)>>17;
  return nativeVisible(u,v) ? v*nativeSize+u : -1;
}
inline int nativeEdge(int logical) { return (logical*nativeSize+size-1)/size; }
inline int logicalAt(int native) { return native*size/nativeSize; }
inline int stageIndex(int x,int y,bool camp) {
  if(!nativeVisible(x,y)) return -1;
  const int u=logicalAt(x), v=logicalAt(y);
  return camp ? campIndex(u,v) : legacyIndex(u,v);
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
