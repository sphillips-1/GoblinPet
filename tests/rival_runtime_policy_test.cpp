#include "rival_runtime_policy.h"
#include <cassert>
using namespace rival_runtime_policy;
struct Allocator {
  uint32_t count=0; bool fail=false;
  bool next(uint32_t &out) { if (fail) return false; out=++count; return true; }
};
int main() {
  assert(!due(10,5,6) && due(11,5,6));
  assert(due(3,UINT32_MAX-2,6));
  uint8_t mac[6]{};
  assert(!unicastSource(nullptr) && !unicastSource(mac));
  mac[0]=0xff; assert(!unicastSource(mac));
  mac[0]=2; assert(unicastSource(mac));
  LinkGuard g;
  assert(!g.changed(false,false,1,2));
  g.start(4,6);
  assert(!g.changed(true,true,4,6));
  assert(g.changed(false,true,4,6) && g.changed(true,false,4,6));
  assert(g.changed(true,true,5,6) && g.changed(true,true,4,11));
  g.clear(); assert(!g.active && !g.changed(false,false,0,0));
  Projection projection; Allocator a;
  rival_snapshot::Snapshot s, out;
  s.tribeId=9; s.leaders[0].role=1; s.leaders[0].power=10; s.leaders[0].population=1;
  assert(projection.update(s,a,out) && out.revision==1 && a.count==1);
  s.revision=500;
  assert(projection.update(s,a,out) && out.revision==1 && a.count==1);
  s.readiness=10; a.fail=true;
  assert(!projection.update(s,a,out) && out.revision==1 && out.readiness==0);
  a.fail=false;
  assert(projection.update(s,a,out) && out.revision==2 && out.readiness==10);
  s.tribeId=10;
  assert(!projection.update(s,a,out) && a.count==2);
  s.tribeId=9; s.readiness=101;
  assert(!projection.update(s,a,out) && a.count==2);
}
