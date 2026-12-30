#include "rival_live_wire.h"
#include <cassert>
#include <cstring>

// Deterministic framing test double. Never use as a production MAC.
static bool mac(const uint8_t *key, size_t kn, const uint8_t *p, size_t n, uint8_t *out) {
  if (kn != rival_envelope::keySize) return false;
  uint32_t h = 2166136261u;
  for (size_t i=0; i<kn; ++i) h=(h^key[i])*16777619u;
  for (size_t i=0; i<n; ++i) h=(h^p[i])*16777619u;
  for (size_t i=0; i<rival_envelope::tagSize; ++i) {
    h=(h^uint32_t(i))*16777619u; out[i]=uint8_t(h>>16);
  }
  return true;
}
static bool failMac(const uint8_t *, size_t, const uint8_t *, size_t, uint8_t *) { return false; }

int main() {
  using namespace rival_live;
  const uint8_t key[32]{1,2,3}, wrong[32]{9};
  rival_session::Frame frame{11, 22, 33, 44, 55}, decoded{};
  Event original{Kind::Accept, Mode::Cooperative, 1234, 100, 120, 2, 6, 5678, 1}, event{};
  uint8_t bytes[wireSize+1], bad[wireSize];
  memset(bytes,0xa5,sizeof bytes);
  assert(!encode(frame,12,original,key,32,failMac,bytes,sizeof bytes));
  assert(!encode(frame,12,original,key,32,mac,bytes,wireSize-1));
  assert(!encode(frame,11,original,key,32,mac,bytes,sizeof bytes));
  for (uint8_t b: bytes) assert(b==0xa5);
  assert(encode(frame,12,original,key,32,mac,bytes,sizeof bytes));
  assert(bytes[wireSize]==0xa5 && !memcmp(bytes,"GVLE",4));
  assert(decode(bytes,wireSize,11,12,key,32,mac,decoded,event));
  assert(decoded.id==11 && decoded.echoNonce==22 && decoded.senderNonce==33 &&
         decoded.sequence==44 && decoded.revision==55);
  assert(event.kind==original.kind && sameResult(event,original));
  assert(!decode(bytes,wireSize,11,12,wrong,32,mac,decoded,event));
  assert(!decode(bytes,wireSize,12,11,key,32,mac,decoded,event));
  assert(!decode(bytes,wireSize,11,12,key,32,failMac,decoded,event));
  for (size_t n=0; n<wireSize; ++n) assert(!decode(bytes,n,11,12,key,32,mac,decoded,event));
  assert(!decode(bytes,wireSize+1,11,12,key,32,mac,decoded,event));
  for (size_t i=0; i<wireSize; ++i) {
    memcpy(bad,bytes,wireSize); bad[i]^=1;
    assert(!decode(bad,wireSize,11,12,key,32,mac,decoded,event));
    assert(decoded.sequence==44 && sameResult(event,original));
  }
  // Authenticated malformed fields must still be rejected.
  for (size_t i=29; i<32; ++i) {
    memcpy(bad,bytes,wireSize); bad[rival_envelope::headerSize+i]=1;
    assert(mac(key,32,bad,signedSize,bad+signedSize));
    assert(!decode(bad,wireSize,11,12,key,32,mac,decoded,event));
  }
  Event invalid=original; invalid.legend=0; assert(!valid(invalid));
  invalid=original; invalid.secondSerial=0; assert(!valid(invalid));
  invalid=original; invalid.firstPower=39; assert(!valid(invalid));
  invalid=original; invalid.secondPower=217; assert(!valid(invalid));
  invalid=original; invalid.firstDie=7; assert(!valid(invalid));
  invalid=original; invalid.kind=Kind::Invite; assert(!valid(invalid));
  invalid=original; invalid.mode=Mode::Tribal; invalid.legend=0; assert(!valid(invalid));
  invalid.secondSerial=0; assert(valid(invalid));
  frame.senderNonce=frame.echoNonce;
  assert(!encode(frame,12,original,key,32,mac,bytes,sizeof bytes));
}
