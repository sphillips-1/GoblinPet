#pragma once
#include <TFT_eSPI.h>
#include "king_game_view.h"

namespace king146 {
// Shared screens draw their artwork into the staging sprite. Retain text
// commands so they can be painted with native glyphs after scene composition.
class KingStage : public TFT_eSprite {
  struct Text {
    int x,y,font;
    uint16_t color;
    bool centered;
    char value[112];
  };
  Text labels[96]{};
  int count=0;
  uint16_t ink=0xffff;
  bool capture=false;
  int label(const String &value,int x,int y,int font,bool centered) {
    if (!capture) {
      return centered ? TFT_eSprite::drawCentreString(value,x,y,font) :
                        TFT_eSprite::drawString(value,x,y,font);
    }
    int i=0;
    for (;i<count;++i)
      if(labels[i].x==x && labels[i].y==y && labels[i].centered==centered) break;
    if(i==count && count<96) ++count;
    if(i<96) {
      Text &t=labels[i];
      t.x=x; t.y=y; t.font=font; t.color=ink; t.centered=centered;
      value.toCharArray(t.value,sizeof t.value);
    }
    return TFT_eSprite::textWidth(value,font);
  }
public:
  explicit KingStage(TFT_eSPI *parent):TFT_eSprite(parent) {}
  // Drawing targets RAM. The inherited TFT_eSPI methods start physical SPI
  // transactions, which the King display driver does not initialize.
  void startWrite() {}
  void endWrite() {}
  void beginLabels() { count=0; capture=true; }
  void setTextColor(uint16_t fg) { ink=fg; TFT_eSprite::setTextColor(fg); }
  void setTextColor(uint16_t fg,uint16_t bg) {
    ink=fg; TFT_eSprite::setTextColor(fg,bg);
  }
  template<class T> int drawCentreString(const T &s,int x,int y,int font) {
    return label(String(s),x,y,font,true);
  }
  template<class T> int drawString(const T &s,int x,int y,int font) {
    return label(String(s),x,y,font,false);
  }
  void paintLabels(TFT_eSprite &out) const {
    using namespace kingGameView;
    for(int i=0;i<count;++i) {
      const Text &t=labels[i];
      // The legacy layout is mapped into a round-safe inset. Anchor each
      // label at its original baseline and fit it inside the visible row.
      int y=insetY+t.y*insetHeight/legacyHeight;
      int half=legacyHalfWidth(y);
      if(!half) continue;
      int x=size/2-half+t.x*(2*half)/legacyWidth;
      int nx=nativeEdge(x), ny=nativeEdge(y);
      int font=t.font>=2 ? 4 : 2;
      String value(t.value);
      int width=out.textWidth(value,font);
      // Fall back to the smaller native font when the label is long.
      int available=2*min(nx-nativeEdge(size/2-half),
                          nativeEdge(size/2+half)-nx);
      if(!t.centered) available=nativeEdge(size/2+half)-nx;
      if(width>available && font==4) { font=2; width=out.textWidth(value,font); }
      if(width>available) { font=1; width=out.textWidth(value,font); }
      if(available<=0) continue;
      if(width>available) {
        while(value.length() && out.textWidth(value+"...",font)>available)
          value.remove(value.length()-1);
        value+="...";
      }
      out.setTextColor(t.color);
      if(t.centered) out.drawCentreString(value,nx,ny,font);
      else out.drawString(value,nx,ny,font);
    }
  }
};
}
