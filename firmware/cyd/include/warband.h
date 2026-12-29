#pragma once
#include "chieftain_training.h"
#include "warband_recruitment.h"

namespace warband {
struct View {
  unsigned population=0, trained=0, recruits=0;
  uint64_t practice=0;
  chieftain::CombatSupport roles{};
  uint16_t power=0;
};

template<class Session>
inline View project(const Session &session, unsigned leader) {
  View v;
  if (!session.ready() || leader>=4) return v;
  const auto &circle=session.current().circle;
  if (leader && circle.followers[leader-1]==inner_circle::vacant) return v;
  const uint64_t leaderCredit=session.leaderPractice(leader);
  v.recruits=recruitment(leaderCredit);
  v.population=1+v.recruits;
  v.practice=leaderCredit;
  unsigned count=1, ordinal=0, leaders[4]={0}, index=0;
  for (unsigned l=1;l<4;++l)
    if (circle.followers[l-1]!=inner_circle::vacant) leaders[count++]=l;
  for (unsigned i=0;i<count;++i) if (leaders[i]==leader) index=i;
  unsigned members=0;
  for (int slot=0;slot<tribe::slots;++slot)
    if (session.presentFollower(slot) && circle.followers[0]!=slot &&
        circle.followers[1]!=slot && circle.followers[2]!=slot) ++members;
  unsigned share=members/count+(index<members%count ? 1 : 0);
  uint64_t average=0, remainder=0;
  for (int slot=0;slot<tribe::slots;++slot) {
    if (!session.presentFollower(slot) || circle.followers[0]==slot ||
        circle.followers[1]==slot || circle.followers[2]==slot) continue;
    unsigned owner=leaders[ordinal++ % count];
    if (owner!=leader) continue;
    ++v.population;
    const uint64_t credit=session.followerPractice(slot);
    v.practice=chieftain::sumPractice(v.practice,credit);
    average+=credit/share;
    remainder+=credit%share;
    auto role=session.followerRole(slot);
    if (inner_circle::validArchetype(role)) { ++v.trained; v.roles.add(role); }
  }
  // The existing power formula uses 32-bit multiplication. Its population
  // contribution approaches 20, so a bounded input safely preserves it.
  unsigned powerCount=v.population-1;
  if (powerCount>1000) powerCount=1000;
  v.power=chieftain::playerPower(leaderCredit,share ? chieftain::sumPractice(average,remainder/share) : 0,powerCount);
  return v;
}
enum class CampTier : uint8_t { Bedrolls, Village, Fortified };
inline CampTier campTier(uint64_t earned) {
  return earned>=200 ? CampTier::Fortified : earned>=50 ? CampTier::Village : CampTier::Bedrolls;
}
}
