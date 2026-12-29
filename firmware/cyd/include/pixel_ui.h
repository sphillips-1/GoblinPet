#pragma once
#include <stdint.h>
#include <string.h>

namespace pixelUi {
constexpr uint16_t background=0x0842, border=0x6b6d, card=0x1928, white=0xffdf, gold=0xff45;
struct Rect {
  int x,y,w,h;
  bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
};
inline void span(uint16_t *row, int x, int n, uint16_t color) {
  const int begin=x>0?x:0, end=x+n<320?x+n:320;
  for (int i=begin;i<end;++i) row[i]=color;
}
inline void rect(uint16_t *row, int y, int x, int top, int w, int h, uint16_t color) {
  if (y >= top && y < top + h) span(row, x, w, color);
}
// Small readable, original 5x7 uppercase pixel lettering for the HUD.
inline const uint8_t *glyph(char c) {
  static constexpr uint8_t letters[26][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
  };
  static constexpr uint8_t digits[10][7] = {
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
  };
  static constexpr uint8_t colon[7]={0,4,4,0,4,4,0}, blank[7]={};
  if (c >= 'A' && c <= 'Z') return letters[c-'A'];
  if (c >= '0' && c <= '9') return digits[c-'0'];
  return c == ':' ? colon : blank;
}
inline void text(uint16_t *row,int y,int center,int top,const char *label,uint16_t color,int scale=1) {
  if (y < top || y >= top+7*scale) return;
  int x = center - (int(strlen(label))*6-1)*scale/2;
  for (const char *p=label; *p; ++p,x+=6*scale) {
    const uint8_t bits=glyph(*p)[(y-top)/scale];
    for (int i=0;i<5;++i) if (bits & (16>>i)) span(row,x+i*scale,scale,color);
  }
}
} // namespace pixelUi
