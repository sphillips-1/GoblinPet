#pragma once
#include "sleep_policy.h"
namespace bedtimeScreen {
bool active = false;

bool scheduled() {
  const time_t utc = time(nullptr);
  tm local{};
  return sleepPolicy::scheduled(utc > 1700000000 && localtime_r(&utc, &local) && life::bedtime(local.tm_hour));
}

// Turn the resting frame sideways at a uniform scale around its visible center.
void sleeper(const uint16_t *pixels, int width, int height, int center, int feet,
             int bodyHeight, int x, int y) {
  constexpr int size = 80;
  uint16_t row[size];
  for (int v=0; v<size; ++v) {
    int sx = center + (size/2-v)*bodyHeight/42;
    for (int u=0; u<size; ++u) {
      int sy = feet + (u-size/2-21)*bodyHeight/42;
      uint16_t c = sx>=0 && sx<width && sy>=0 && sy<height
        ? pgm_read_word(pixels + sy*width + sx) : petTransparent;
      row[u] = c==petTransparent ? TFT_BLACK : c;
    }
    screen.pushImage(x-size/2,y-size/2+v,size,1,row);
  }
  screen.setTextColor(0xb6df,TFT_BLACK);
  screen.drawCentreString("z",x-17,y-42,2);
  screen.drawCentreString("Z",x-4,y-58,2);
}

void draw() {
  screen.fillScreen(TFT_BLACK);
  if (!localCamp::trainingBusy()) sleeper(petArt[0],petArtWidth,petArtHeight,petIdleCenterX,petIdleFeet,petIdleHeight,160,130);
  // Occupied cohorts must not appear as idle sleepers while away, even
  // when the bedtime display takes over an active fight or mentoring.
  if (localCamp::followersBusy()) {
    screen.setTextColor(0xb6df,TFT_BLACK);
    screen.drawCentreString(localCamp::activation.training.current().recovering() ?
        "Tribe recovering" : "Away together",160,110,2);
    return;
  }
  int n=0;
  for (int slot=0;slot<tribe::slots;++slot) {
    auto raw=localCamp::game.scouts[slot];
    if (!raw || (raw & tribe::lost) || !localCamp::scoutAvailable(slot+1)) continue;
    int id=localCamp::scoutArt(slot);
    const auto &clip = clearing::clips[id-40];
    if (!clip.count) continue;
    sleeper(clip.frames[0],clearing::walkW,clearing::walkH,clearing::walkW/2,
            clearing::walkH,21,n%2 ? 260 : 60,n<2 ? 72 : 188);
    if (++n==clearing::capacity) break;
  }
}
}
