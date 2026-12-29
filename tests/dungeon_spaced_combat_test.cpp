#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

using std::abs;

constexpr int displayWidth=320;
constexpr uint16_t petTransparent=0xf81f;
int min(int a,int b){return a<b?a:b;}
int max(int a,int b){return a>b?a:b;}
int constrain(int x,int a,int b){return x<a?a:x>b?b:x;}
#include "dungeon_party.h"

namespace clearing {
constexpr int walkW=36, walkH=38;
struct Clip { const uint16_t (*frames)[walkW*walkH]; int count; };
Clip clips[18];
}
namespace artAnimation {
struct Strip { int frames,feet,top,height; const uint16_t *rows,*pixels; };
struct Cache {
  const uint16_t *ant,*cat;
  Strip walk[18],primary[18],hurt[18],special[11];
};
Cache active{};
}
const uint16_t *petArt[15];
constexpr int petArtWidth=37, petArtHeight=29;
const uint16_t still[1]={};
const uint16_t stillScout[1][clearing::walkW*clearing::walkH]={};
namespace anim2 {
struct Clip {
  int left,w;
  const uint16_t *line(int,int,int) const {return nullptr;}
};
const Clip *pick(int,int){return nullptr;}
}
#include "dungeon_scouts.h"

int main() {
  for (auto &clip:clearing::clips) clip={stillScout,1};
  using namespace dungeonParty;
  static_assert(combatRole(40)==CombatRole::Ranged && combatRole(47)==CombatRole::Ranged);
  static_assert(combatRole(45)==CombatRole::Caster && combatRole(48)==CombatRole::Caster &&
                combatRole(56)==CombatRole::Caster);
  static_assert(combatRole(43)==CombatRole::Stealth && combatRole(42)==CombatRole::Melee);
  for (int size:{0,1,8,24,25,65}) {
    tribe::Save save;
    // Put rare roles beyond the normal display limit.
    for (int i=0;i<size;++i) save.scouts[i]=i==24 ? 43 : i==25 ? 48 : i==26 ? 40 : 42;
    dungeonParty::Formation party;
    party.prepare(save);
    assert(party.count==size && party.visibleCount()==size);
    party.spacedCombat=true;
    assert(party.visibleCount()==(size>24?24:size));
    int roles[4]{};
    for (int i=0;i<party.visibleCount();++i)
      ++roles[int(combatRole(party.scouts[party.visibleScout(i)].id))];
    if (size==65) for (int role:roles) assert(role>0);
    for (int t=0;t<180;++t) {
      party.advance(true,244);
      int lastFeet=0;
      bool seen[tribe::slots]{};
      for (int i=0;i<party.visibleCount();++i) {
        int rank=party.order[i];
        assert(rank>=0 && rank<party.visibleCount() && !seen[rank]);
        seen[rank]=true;
        const auto &s=party.scouts[party.visibleScout(rank)];
        const auto &p=party.poses[s.slot-1];
        assert(p.x+party.width<=320 && p.feet<=166 && p.feet>=lastFeet);
        lastFeet=p.feet;
        if (t>150) {
          switch (combatRole(s.id)) {
            case CombatRole::Melee: assert(p.x>=140 && p.x<=188); break;
            case CombatRole::Ranged: assert(p.x<=76); break;
            case CombatRole::Caster: assert(p.x<=83); break;
            case CombatRole::Stealth: assert(p.x>=264); break;
          }
        }
      }
      uint16_t guarded[322];
      for (auto &pixel:guarded) pixel=petTransparent;
      party.draw(guarded+1,t*2,t,true,false);
      assert(guarded[0]==petTransparent && guarded[321]==petTransparent);
      party.strikes(guarded+1,t*2,t*100,244);
      assert(guarded[0]==petTransparent && guarded[321]==petTransparent);
    }
    party.spacedCombat=false;
    assert(party.visibleCount()==size);
    party.advance(false,244);
    assert(party.count==size && save.party()==size+1);
  }
}
