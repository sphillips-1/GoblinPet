#include "rival_hkdf.h"
#include <assert.h>

using namespace rival_hkdf;

static unsigned digit(char c) { return c <= '9' ? unsigned(c-'0') : unsigned(c-'a'+10); }
static void unhex(const char *s, uint8_t *out, size_t n) {
  for (size_t i=0; i<n; ++i) out[i]=uint8_t(16*digit(s[2*i])+digit(s[2*i+1]));
}
struct Vector {
  uint8_t ikm[80]{}, salt[80]{}, info[80]{}, prk[32]{}, okm[82]{};
  size_t ikmSize=0, saltSize=0, infoSize=0, outSize=0;
};
static Vector *v;
static size_t calls, failAt;
// Verify each HMAC request against the RFC vector, then return its known
// answer. This fixture tests HKDF framing without a host crypto dependency.
static bool fixture(const uint8_t *key, size_t kn, const uint8_t *data, size_t n, uint8_t *out) {
  size_t step=calls++;
  if (step==failAt) { memset(out, 0xff, 32); return false; }
  uint8_t zeros[32]{}, input[32+80+1]{};
  if (!step) {
    assert(kn==(v->saltSize ? v->saltSize : 32));
    assert(!memcmp(key, v->saltSize ? v->salt : zeros, kn));
    assert(n==v->ikmSize && !memcmp(data,v->ikm,n));
    memcpy(out,v->prk,32); return true;
  }
  size_t previous=step==1 ? 0 : 32;
  assert(kn==32 && !memcmp(key,v->prk,32));
  if (previous) memcpy(input,v->okm+(step-2)*32,32);
  memcpy(input+previous,v->info,v->infoSize);
  input[previous+v->infoSize]=uint8_t(step);
  assert(n==previous+v->infoSize+1 && !memcmp(data,input,n));
  size_t offset=(step-1)*32;
  assert(offset<v->outSize);
  memset(out,0,32);
  memcpy(out,v->okm+offset,v->outSize-offset<32 ? v->outSize-offset : 32);
  return true;
}
static void check(Vector &vector) {
  v=&vector;
  uint8_t out[maxOutput];
  calls=0; failAt=SIZE_MAX;
  assert(derive(fixture,v->ikm,v->ikmSize,v->saltSize?v->salt:nullptr,v->saltSize,
                v->infoSize?v->info:nullptr,v->infoSize,out,v->outSize));
  assert(calls==1+(v->outSize+31)/32 && !memcmp(out,v->okm,v->outSize));
  for (size_t failure=0;failure<calls;++failure) {
    size_t expectedCalls=calls;
    memset(out,0xa5,sizeof out); calls=0; failAt=failure;
    assert(!derive(fixture,v->ikm,v->ikmSize,v->saltSize?v->salt:nullptr,v->saltSize,
                   v->infoSize?v->info:nullptr,v->infoSize,out,v->outSize));
    assert(calls==failure+1 && expectedCalls>failure);
    for (uint8_t b:out) assert(b==0xa5);
    calls=expectedCalls;
  }
}
static bool zeros(const uint8_t *, size_t, const uint8_t *, size_t, uint8_t *out) {
  ++calls; memset(out,0,32); return true;
}
int main() {
  // RFC 5869 Appendix A.1–A.3, SHA-256.
  Vector a;
  memset(a.ikm,0x0b,22); a.ikmSize=22; a.saltSize=13; a.infoSize=10; a.outSize=42;
  for (size_t i=0;i<a.saltSize;++i) a.salt[i]=uint8_t(i);
  for (size_t i=0;i<a.infoSize;++i) a.info[i]=uint8_t(0xf0+i);
  unhex("077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5",a.prk,32);
  unhex("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865",a.okm,42);
  check(a);
  Vector b;
  b.ikmSize=b.saltSize=b.infoSize=80; b.outSize=82;
  for (size_t i=0;i<80;++i) {
    b.ikm[i]=uint8_t(i); b.salt[i]=uint8_t(0x60+i); b.info[i]=uint8_t(0xb0+i);
  }
  unhex("06a6b88c5853361a06104c9ceb35b45cef760014904671014a193f40c15fc244",b.prk,32);
  unhex("b11e398dc80327a1c8e7f78c596a49344f012eda2d4efad8a050cc4c19afa97c"
        "59045a99cac7827271cb41c65e590e09da3275600c2f09b8367793a9aca3db71"
        "cc30c58179ec3e87c14c01d5c1f3434f1d87",b.okm,82);
  check(b);
  Vector c;
  memset(c.ikm,0x0b,22); c.ikmSize=22; c.outSize=42;
  unhex("19ef24a32c717b167f33a91d6f648bdf96596776afdb6377ac434c1c293ccb04",c.prk,32);
  unhex("8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8",c.okm,42);
  check(c);
  uint8_t data[maxInput+1]{}, info[maxInfo+1]{}, out[maxOutput+1]{};
  calls=0;
  assert(!derive(nullptr,data,1,nullptr,0,nullptr,0,out,1));
  assert(!derive(zeros,nullptr,1,nullptr,0,nullptr,0,out,1));
  assert(!derive(zeros,data,1,nullptr,1,nullptr,0,out,1));
  assert(!derive(zeros,data,1,nullptr,0,nullptr,1,out,1));
  assert(!derive(zeros,data,1,nullptr,0,nullptr,0,nullptr,1));
  assert(!derive(zeros,data,1,nullptr,0,nullptr,0,out,0));
  assert(!derive(zeros,data,maxInput+1,nullptr,0,nullptr,0,out,1));
  assert(!derive(zeros,data,1,data,maxInput+1,nullptr,0,out,1));
  assert(!derive(zeros,data,1,nullptr,0,info,maxInfo+1,out,1));
  assert(!derive(zeros,data,1,nullptr,0,nullptr,0,out,maxOutput+1));
  assert(!calls);
  assert(derive(zeros,data,maxInput,data,maxInput,info,maxInfo,out,maxOutput) && calls==5);
  assert(derive(zeros,nullptr,0,nullptr,0,nullptr,0,out,1) && calls==7);
}
