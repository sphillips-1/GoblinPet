#pragma once
#include "chieftain_equipment.h"

// Shared native-pixel compositor, independent of storage and TFT. Original
// modular accessories never replace the existing art/weapon or its identity.
// Armor pixels are limited to opaque torso pixels; the crown sits above the
// face. The original sprite is unchanged at tier zero.
namespace chiefVisual {
constexpr uint16_t transparent = 0xf81f;
constexpr uint16_t rim = 0x2945, bronze = 0xd4a4, silver = 0xc69a,
                   gold = 0xfda5, shine = 0xffd0, gem = 0x24df;
inline int magnitude(int x) { return x < 0 ? -x : x; }

struct Sprite {
  const uint16_t *art;
  int w,h,idleHeight,idleFeet,anchor,scale,left,top,outW,outH,head,cx,headY,feetY;
  chieftain::Equipment tier;
  Sprite(const uint16_t *pixels,int width,int height,int restingHeight,int restingFeet,
         int center,int cx,int feet,int target,chieftain::Equipment equipment)
      : art(pixels),w(width),h(height),idleHeight(restingHeight),idleFeet(restingFeet),
        anchor(center),scale(target),left(cx),top(feet),outW(0),outH(0),head(0),cx(cx),headY(feet),feetY(feet),tier(equipment) {
    if (!art || w<=0 || h<=0 || idleHeight<=0 || scale<=0) return;
    outW=w*scale/idleHeight; outH=h*scale/idleHeight;
    left=cx-anchor*scale/idleHeight;
    top=feet-(idleFeet*outH+h-1)/h;
    // Follow small head motion in the same frame. Inspect only the central
    // head region near the known resting top, never a distant weapon tip.
    head=idleFeet-idleHeight;
    const int radius=idleHeight/6+1;
    bool found=false;
    for(int y=head-3;y<=head+4 && !found;++y) {
      if(y<0 || y>=h) continue;
      for(int x=anchor-radius;x<=anchor+radius;++x) {
        if(x>=0 && x<w && art[y*w+x]!=transparent) {
          head=y; found=true; break;
        }
      }
    }
    headY=top+head*outH/h;
    feetY=top+idleFeet*outH/h;
  }
  int center() const { return cx; }
  // Native sample; also allows headgear to extend above the art canvas.
  uint16_t pixel(int x,int y) const {
    if (!outW || !outH) return transparent;
    uint16_t base=transparent;
    if(x>=left && x<left+outW && y>=top && y<top+outH)
      base=art[(y-top)*h/outH*w+(x-left)*w/outW];
    if(tier==chieftain::Equipment::Original) return base;
    // Coordinates are in a 24-unit resting silhouette, independent of
    // sprite sheet padding, canvas dimensions and rendering scale.
    if(x<cx-scale/2 || x>cx+scale/2 || y<headY-scale/3-2 || y>feetY) return base;
    const int ux=(x-cx)*24/scale;
    const int ay=magnitude(ux);
    if(ay>9) return base;
    const int above=(headY-y)*24/scale;
    const int bodyY=(feetY-y)*24/scale;
    const bool gilded=tier==chieftain::Equipment::Gold;
    const uint16_t metal=gilded?gold:silver;
    // Crown uses an outline, three prongs and a jewel, not a face mask.
    if(tier>=chieftain::Equipment::Crown && y<headY && above<=5 && base==transparent) {
      if(ay<=1 && above==2) return gem;
      if(ay<=7 && above>=0 && above<=2) return above<=1?rim:metal;
      if(above>=3 && (ay<=1 || (ay>=5 && ay<=7)))
        return above==5?shine:metal;
    }
    if(base==transparent) return base;
    if(tier>=chieftain::Equipment::Iron && bodyY>=10 && bodyY<=14 && ay>=4 && ay<=8)
      return (bodyY==10 || ay==8)?rim:bodyY==14?shine:metal;
    // Bronze clasp/strap, retained as a gold clasp on the final tier.
    if(bodyY>=8 && bodyY<=10 && ay<=2)
      return bodyY==8?rim:gilded?gold:bronze;
    return base;
  }
  void paint(uint16_t *row,int y,int lo=0,int hi=320) const {
    if(!outW || !outH || (y<top+head*outH/h-scale/3-2 && y<top) || y>=top+outH) return;
    const int ext=scale/2+1;
    int begin=left<center()-ext?left:center()-ext;
    int end=left+outW>center()+ext?left+outW:center()+ext;
    if(begin<lo) begin=lo;
    if(end>hi) end=hi;
    for(int x=begin;x<end;++x) {
      const auto c=pixel(x,y);
      if(c!=transparent) row[x]=c;
    }
  }
};
} // namespace chiefVisual
