#pragma once
#include "king_game_view.h"
#include <stddef.h>

namespace kingMenuView {
using Rect=kingGameView::NativeRect;
constexpr Rect circleAction(int i) { return {214,104+44*i,132,38}; }
constexpr Rect back() { return {136,306,140,42}; }
constexpr Rect tribeAction(int i,int count) {
  return count==1 ? Rect{144,266,124,40} : count==2 ? Rect{104+108*i,266,96,40} :
         Rect{72+92*i,266,84,40};
}
constexpr Rect previous() { return {104,315,82,34}; }
constexpr Rect next() { return {226,315,82,34}; }
constexpr Rect campAction(int i) { return {116+(i%2)*96,308+(i/2)*40,84,36}; }
constexpr Rect freeGoblin() { return {136,306,140,42}; }
constexpr int rowsPerPage=3;
struct Line { const char *text; size_t length; };
inline Line lineAt(const char *text,int index) {
  if (!text || index<0) return {nullptr,0};
  while (index-- > 0) {
    while (*text && *text!='\n') ++text;
    if (!*text) return {nullptr,0};
    ++text;
  }
  const char *end=text;
  while (*end && *end!='\n') ++end;
  return end==text ? Line{nullptr,0} : Line{text,size_t(end-text)};
}
inline int tribePages(const char *text) {
  int rows=0;
  while (lineAt(text,rows+1).text) ++rows; // First line is the heading.
  return rows ? (rows+rowsPerPage-1)/rowsPerPage : 1;
}
}
