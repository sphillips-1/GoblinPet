#include "rival_revision.h"
#include <assert.h>

using namespace rival_revision;
constexpr uint64_t identity=0x123456789abcdef0ULL;
struct Memory {
  uint8_t data[recordSize]{};
  bool present=false, readError=false, writeError=false, commitError=false, corrupt=false;
  size_t reads=0, writes=0, failRead=SIZE_MAX;
  Read read(uint8_t *out,size_t n) {
    ++reads;
    if (readError || reads==failRead || n!=sizeof data) return Read::Error;
    if (!present) return Read::Missing;
    memcpy(out,data,n);
    if (corrupt) out[8]^=1;
    return Read::Present;
  }
  bool write(const uint8_t *p,size_t n) {
    ++writes;
    if (writeError || n!=sizeof data) return false;
    memcpy(data,p,n); present=true;
    return !commitError; // A failed commit may still have reached storage.
  }
};
static uint32_t high(const Memory &m) {
  uint32_t n=0; assert(decode(m.data,identity,n)); return n;
}
static void seed(Memory &m,uint32_t n) {
  encode(identity,n,m.data); m.present=true;
}
int main() {
  Memory m;
  Allocator<Memory> a(m);
  uint32_t n=999;
  assert(a.state()==State::Closed && !a.next(n) && n==999);
  assert(a.begin(identity)==State::Missing && !a.next(n));
  assert(a.createForNewIdentity() && high(m)==0 && m.writes==1);
  assert(!a.createForNewIdentity());
  for (uint32_t i=1;i<=1000;++i) { assert(a.next(n) && n==i); }
  assert(m.writes==17 && high(m)==1024); // one creation, sixteen reservations
  // A reboot abandons the unused portion of the last reservation.
  Allocator<Memory> reboot(m);
  assert(reboot.begin(identity)==State::Ready);
  assert(reboot.next(n) && n==1025 && high(m)==1088);
  assert(reboot.next(n) && n==1026);
  assert(reboot.begin(identity)==State::Ready && reboot.next(n) && n==1089);
  // Every crash point after a successful reservation skips its remainder.
  for (uint32_t used=0;used<64;++used) {
    Memory s; seed(s,0);
    Allocator<Memory> first(s);
    assert(first.begin(identity)==State::Ready);
    for (uint32_t i=1;i<=used;++i) assert(first.next(n) && n==i);
    Allocator<Memory> after(s);
    assert(after.begin(identity)==State::Ready);
    assert(after.next(n) && n==(used ? 65u : 1u));
  }
  // Detect corruption, unsupported versions and truncated/error reads.
  uint8_t rec[recordSize]; encode(identity,12,rec);
  for (size_t i=0;i<recordSize;++i) {
    Memory s; memcpy(s.data,rec,sizeof rec); s.present=true; s.data[i]^=1;
    Allocator<Memory> bad(s);
    assert(bad.begin(identity)==State::Fault && !bad.next(n) && !bad.createForNewIdentity());
  }
  for (size_t i=4;i<8;++i) {
    Memory s; seed(s,0); s.data[i]^=1; put32(s.data+20,crc(s.data,20));
    Allocator<Memory> bad(s);
    assert(bad.begin(identity)==State::Fault);
  }
  Memory unavailable; unavailable.readError=true;
  Allocator<Memory> no(unavailable);
  assert(no.begin(identity)==State::Fault && !no.createForNewIdentity());
  Memory other; seed(other,64);
  Allocator<Memory> bound(other);
  assert(bound.begin(0)==State::Fault);
  assert(bound.begin(identity+1)==State::Fault && !bound.createForNewIdentity());
  assert(bound.begin(identity)==State::Ready && bound.next(n) && n==65);
  // Failed reserve, uncertain commit, failed readback and corrupted readback
  // must never issue a revision.
  for (unsigned fault=0;fault<4;++fault) {
    Memory s; seed(s,64);
    Allocator<Memory> current(s);
    assert(current.begin(identity)==State::Ready);
    if (fault==0) s.writeError=true;
    if (fault==1) s.commitError=true;
    if (fault==2) s.failRead=s.reads+1;
    if (fault==3) s.corrupt=true;
    n=777;
    assert(!current.next(n) && n==777 && current.state()==State::Fault);
    assert(!current.next(n));
    s.writeError=s.commitError=s.corrupt=false; s.failRead=SIZE_MAX;
    assert(current.begin(identity)==State::Ready && current.next(n));
    assert(n==(fault==0 ? 65u : 129u));
  }
  // Creation rechecks absence, and failures cannot open an allocator.
  Memory fresh; Allocator<Memory> create(fresh);
  assert(create.begin(identity)==State::Missing);
  seed(fresh,50);
  assert(!create.createForNewIdentity() && create.state()==State::Fault && high(fresh)==50);
  Memory cut; Allocator<Memory> interrupted(cut);
  assert(interrupted.begin(identity)==State::Missing);
  cut.commitError=true;
  assert(!interrupted.createForNewIdentity() && interrupted.state()==State::Fault);
  cut.commitError=false;
  assert(interrupted.begin(identity)==State::Ready && interrupted.next(n) && n==1);
  // Last block is shortened without wrapping. Reboot cannot reuse it.
  Memory end; seed(end,UINT32_MAX-2);
  Allocator<Memory> last(end);
  assert(last.begin(identity)==State::Ready && last.next(n) && n==UINT32_MAX-1);
  assert(last.next(n) && n==UINT32_MAX);
  assert(!last.next(n) && n==UINT32_MAX && last.state()==State::Exhausted);
  assert(last.begin(identity)==State::Exhausted && !last.next(n));
  Memory tiny; seed(tiny,0);
  Allocator<Memory,1> single(tiny);
  assert(single.begin(identity)==State::Ready && single.next(n) && n==1 && single.next(n) && n==2);
  assert(tiny.writes==2);
}
