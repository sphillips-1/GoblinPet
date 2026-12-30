#pragma once
#include "anim5_projectiles.h"
namespace dungeonParty {
struct Attack {
  const uint16_t *offsets, *pixels;
  int frames, feet;
};
static Attack attacks[18];
#include "anim4_special.h"
namespace anim1 {
struct Hurt { Attack clip; int top, height; };
static Hurt hurts[18];
static_assert(sizeof(hurts)/sizeof(*hurts) == sizeof(attacks)/sizeof(*attacks), "Missing scout Hurt");
// Enemy reaches maximum extension at tick 11 of each 16-tick swing.
inline int age(int tick, int rank, int count) {
  return count && tick / 16 % count == rank ? tick % 16 - 11 : -1;
}
inline int recoil(int age) { return age == 0 ? 6 : age == 1 ? 4 : age == 2 ? 2 : 0; }
}
static_assert(sizeof(attacks)/sizeof(*attacks) == sizeof(tribe::classes)/sizeof(*tribe::classes),
              "Missing scout attack");

// Called once after card initialization, including when no card mounted.
inline void bindAnimation() {
  const auto &cache=artAnimation::active;
#ifdef CYD_PET_CAT
  auto leader=cache.cat;
#else
  auto leader=cache.ant;
#endif
#ifndef KING_GAME_146
  for (int i=0;i<15;i++) petArt[i]=leader ? leader+i*petArtWidth*petArtHeight : still;
#endif
  for (int i=0;i<18;i++) {
    const auto &w=cache.walk[i];
    clearing::clips[i]={w.frames ? reinterpret_cast<const uint16_t (*)[1368]>(w.pixels) : stillScout,
                        w.frames ? int(w.frames) : 1};
    const auto &a=cache.primary[i];
    // Original ATK1 stores crops without the corresponding v1 foot anchors.
    constexpr uint8_t feet[]={57,57,59,60,56,58,56,59,58,57,57,57,57,58,57,56,63,56};
    attacks[i]={a.rows,a.pixels,a.frames,a.frames ? a.feet : feet[i]};
    const auto &h=cache.hurt[i];
    anim1::hurts[i]={{h.rows,h.pixels,h.frames,h.feet},h.top,h.height};
  }
  if (!leader) return;
  int index=0;
  for (auto &special:anim4::specials) {
    const auto &s=cache.special[index++];
    special.clip={s.rows,s.pixels,s.top,s.height,s.frames,s.feet};
  }
}

// Stagger three groups so a full tribe doesn't obscure the leader.
inline int phase(int rank, int tick) { return (tick + 4 * (rank % 3)) % 12; }

// Persistent visual positions, indexed by stable tribe slot. Update once per
// rendered frame, never per scanline. No gameplay RNG or save changes.
inline int swarmWave(int t, int period) {
  t %= period;
  return t < period/2 ? t*100/(period/2) : (period-t)*100/(period-period/2);
}
inline int approach(int from, int to, int speed) {
  return from < to ? min(from+speed,to) : max(from-speed,to);
}
inline void Formation::advance(bool battle, int target) {
  ++motionTick;
  if (battle && spacedCombat) {
    for (int i=0; i<visibleCount(); ++i) {
      const auto s=scouts[visibleScout(i)];
      auto &pos=poses[s.slot-1];
      const uint32_t seed=uint32_t(s.slot)*2654435761u;
      const int wave=swarmWave(int(motionTick%100000)+s.slot*11,31+s.slot%13);
      const int bob=swarmWave(int(motionTick%100000)+s.slot*7,37+s.slot%11);
      int x, feet;
      if (combatRole(s.id)==CombatRole::Stealth) {
        x=target+20+int((seed>>8)%10)+wave/20;
        feet=110+int((seed>>16)%48)+bob/20;
      } else if (combatRole(s.id)==CombatRole::Ranged) {
        x=8+int((seed>>8)%55)+wave/8;
        feet=104+int((seed>>16)%48)+bob/12;
      } else if (combatRole(s.id)==CombatRole::Caster) {
        x=15+int((seed>>8)%58)+wave/10;
        feet=100+int((seed>>16)%50)+bob/12;
      } else { // Melee presses the enemy, with staggered approaches.
        x=target-104+int((seed>>8)%36)+wave/9;
        feet=102+int((seed>>16)%54)+bob/12;
      }
      x=constrain(x,0,320-width);
      feet=constrain(feet,65,166);
      if(pos.id!=s.id || pos.slot!=s.slot) pos=s;
      pos.x=uint16_t(approach(pos.x,x,3+s.slot%3));
      pos.feet=uint8_t(approach(pos.feet,feet,1+s.slot%2));
      int j=i;
      while(j>0 && poses[scouts[visibleScout(order[j-1])].slot-1].feet>pos.feet) {
        order[j]=order[j-1]; --j;
      }
      order[j]=i;
    }
    return;
  }
  for (int i=0; i<count; ++i) {
    const auto s=scouts[i];
    auto &pos=poses[s.slot-1];
    if(pos.id!=s.id || pos.slot!=s.slot) pos=s;
    const int seed=s.slot*37;
    const bool ranged=anim5::release(s.id,false)>=0;
    const int wave=swarmWave(int(motionTick%100000)+seed, 29+s.slot%13);
    int x=battle ? (ranged ? 22+seed%95+wave/5 :
      target-width/2-55+seed%72+wave/4) : 8+seed%125+wave/3;
    int feet=65+seed%77+swarmWave(int(motionTick%100000)+seed*2,43)*15/100;
    // Soft separation from neighbors already updated this frame.
    for(int j=0;j<i;++j) {
      const auto &other=poses[scouts[j].slot-1];
      if(abs(int(other.feet)-feet)<9 && abs(int(other.x)-x)<width/2)
        feet += feet>=other.feet ? 9 : -9;
    }
    pos.x=uint16_t(approach(pos.x,constrain(x,0,320-width),2+s.slot%3));
    pos.feet=uint8_t(approach(pos.feet,constrain(feet,55,158),1+s.slot%2));
    int j=i;
    while(j>0 && poses[scouts[order[j-1]].slot-1].feet>pos.feet) {
      order[j]=order[j-1]; --j;
    }
    order[j]=i;
  }
}

void Formation::strikes(uint16_t *row, int y, uint32_t ms, int target) const {
  const int count = visibleCount();
  for (int group = 0; group < count && group < 3; ++group) {
    int t = (ms % 1200 + 400 * group) % 1200;
    if (t < 400) continue;
    // Alternate the source within a group on each volley.
    int cycle = (ms + 400 * group) / 1200;
    const int rank = group + 3 * (cycle % (1 + (count-1-group)/3));
    const auto &original = scouts[visibleScout(rank)];
    const int spriteWidth = width;
    const auto s = poses[original.slot-1];
    int start = s.x + spriteWidth;
    int height = s.feet - spriteWidth/3;
    int end = 125 + 5 * group;
    bool alternate = anim2::pick(s.id-40, cycle) != nullptr;
    int release = anim5::release(s.id, alternate);
    if (release >= 0) {
      int age = t - release;
      if (age < 0) continue;
      int hurt = anim1::age((ms-age)/100, rank, count);
      if (hurt >= 0 && hurt < 4) continue;
      anim5::draw(row, y, age, start, height, target, end, s.id, alternate);
      continue;
    }
    if (t >= 950) continue;
    if (t < 750) {
      int p = t - 400;
    int x = start + (target-start)*p/350;
      int h = height + (end-height)*p/350 - p*(350-p)/1600;
      int d = y > h ? y-h : h-y;
      if (d <= 2)
        for (int k = -10 + d*4; k <= 2-d; ++k)
          if (x+k >= 0 && x+k < 320) row[x+k] = k < -2 ? 0xfd20 : 0xfffe;
    } else {
      int d = y > end ? y-end : end-y;
      int r = t < 850 ? 6 : 10;
      if (d <= r) {
        if (target-d >= 0 && target+d < 320) row[target-d] = row[target+d] = 0xff40;
        if (d < 2) for (int k = -r; k <= r; ++k) if (target+k >= 0 && target+k < 320) row[target+k] = 0xffff;
      }
    }
  }
}
}

void dungeonParty::Formation::draw(uint16_t *row, int y, int tick, bool battle, bool returning) const {
  using namespace clearing;
  if (!count || !width) return;
  const int count = battle ? visibleCount() : this->count;
  for (int n=0; n<count; ++n) {
    const int i=order[n];
    const auto &s = poses[scouts[visibleScout(i)].slot-1];
    const bool flank = spacedCombat && !returning && combatRole(s.id)==CombatRole::Stealth;
    auto put = [&](int x, uint16_t pixel) {
      int out = returning ? 319-x : flank ? 2*(s.x+width/2)-1-x : x;
      if (out >= 0 && out < 320) row[out] = pixel;
    };
    int dy = s.feet - 1 - y;
    int specialFrame;
    const auto *special = anim4::selectClip(s.id, battle, returning, entering, tick, i, count, specialFrame);
    if (special) {
      special->draw(row, dy, specialFrame, s.x + width/2, width, returning, displayWidth);
      continue;
    }
    const auto *variant=battle ? anim2::pick(s.id-40, (tick+4*(i%3))/12) : nullptr;
    if (battle && (attacks[s.id-40].frames || variant)) {
      int age = anim1::age(tick, i, count);
      bool hurt = artAnimation::active.ant && age >= 0 && age < 4;
      const auto &attack = hurt ? anim1::hurts[s.id - 40].clip : attacks[s.id - 40];
      int beat = phase(i, tick);
      int frame = hurt ? (age * (attack.frames - 1) + 1) / 3 : beat < 9 ? beat * attack.frames / 9 : attack.frames-1;
      int sy = attack.feet - dy * walkW / width;
      if (sy < 0 || sy >= 100) continue;
      if (const auto *alt = hurt ? nullptr : variant) {
        const auto *pixels = alt->line(beat, 12, sy);
        if (!pixels) continue;
        int center = s.x + width/2 + (beat >= 3 && beat <= 5 ? width/6 : 0);
        for (int dx=-width*50/walkW-1; dx<=width*50/walkW+1; ++dx) {
          int sx = 50 + dx*walkW/width - alt->left;
          int x = center + dx;
          if (sx<0 || sx>=alt->w || x<0 || x>=320 || pixels[sx]==petTransparent) continue;
          put(x, pixels[sx]);
        }
        continue;
      }
      int offset = 100*frame + sy;
      if (hurt) {
        const auto &clip = anim1::hurts[s.id - 40];
        if (sy < clip.top || sy >= clip.top + clip.height) continue;
        offset = clip.height*frame + sy - clip.top;
      }
      const auto *line = attack.pixels + attack.offsets[offset];
      int first = *line >> 8, last = *line & 255;
      if (!last) continue;
      int center = s.x + width/2 + (hurt ? -anim1::recoil(age) : beat >= 3 && beat <= 5 ? width/6 : 0);
      for (int dx = (first-50)*width/walkW-1; dx <= (last-50)*width/walkW+1; ++dx) {
        int sx = 50 + dx*walkW/width;
        int x = center + dx;
        if (sx < first || sx >= last || x < 0 || x >= 320) continue;
        auto pixel = line[1+sx-first];
        if (pixel != petTransparent) put(x, pixel);
      }
      continue;
    }
    if (dy < 0 || dy >= width * walkH / walkW) continue;
    const auto &clip = clips[s.id - 40];
    const auto *frame = clip.frames[(tick + s.slot) % clip.count];
    int sy = walkH - 1 - dy * walkW / width;
    for (int x = 0; x < width; ++x) {
      auto pixel = frame[sy * walkW + (x * walkW + walkW / 2) / width];
      if (pixel != petTransparent && s.x+x < 320)
        put(s.x+x, pixel);
    }
  }
}

