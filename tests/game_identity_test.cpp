#include "game_identity.h"
#include <cassert>
using namespace game_identity;

// The fake verifier models the storage policy, not P-256 cryptography.
struct FakeCrypto {
  bool good = true;
  bool generate(Identity &i) {
    i.id = 0x123456789abcdef0ULL; i.privateKey[0] = 5; return good;
  }
  bool validate(const Identity &i) {
    return good && i.privateKey[0] == 5 &&
           (!i.ready || (i.certificate[13] == 4 && i.certificate[14] == 7 &&
                          i.caPublic[1] == 8 && i.certificate[78] == 9));
  }
};
struct FakeStore {
  uint8_t data[recordSize]{};
  bool present = false, readError = false, writeError = false, corruptWrite = false;
  unsigned writes = 0;
  Read read(uint8_t *out, size_t n) {
    if (readError || n != sizeof data) return Read::Error;
    if (!present) return Read::Missing;
    memcpy(out, data, n); return Read::Present;
  }
  bool write(const uint8_t *in, size_t n) {
    ++writes;
    if (writeError || n != sizeof data) return false;
    memcpy(data, in, n); present = true;
    if (corruptWrite) data[0] ^= 1;
    return true;
  }
};
int main() {
  FakeStore store; FakeCrypto crypto; Identity i;
  assert(load(store, crypto, 1, i) == State::Missing);
  assert(begin(store, crypto, 1, i) && !i.ready && i.id == 0x123456789abcdef0ULL);
  assert(store.writes == 1 && load(store, crypto, 1, i) == State::Pending);
  assert(begin(store, crypto, 1, i) && store.writes == 1);
  assert(load(store, crypto, 2, i) == State::Fault);
  assert(!begin(store, crypto, 2, i) && store.writes == 1);
  uint8_t ca[publicSize]{4,8}, cert[certSize]{};
  memcpy(cert, "GVC1", 4); putId(cert+4, 0x123456789abcdef0ULL);
  cert[12]=1; cert[13]=4; cert[14]=7; cert[78]=9; cert[110]=1;
  assert(!install(store, crypto, 1, nullptr, cert) && store.writes == 1);
  auto bad = cert[4]; cert[4] ^= 1;
  assert(!install(store, crypto, 1, ca, cert) && store.writes == 1);
  cert[4] = bad; cert[78]=0;
  assert(!install(store, crypto, 1, ca, cert) && store.writes == 1);
  cert[78]=9;
  assert(install(store, crypto, 1, ca, cert) && store.writes == 2);
  assert(load(store, crypto, 1, i) == State::Ready && i.ready);
  assert(!install(store, crypto, 1, ca, cert) && store.writes == 2);
  store.data[0] ^= 1;
  assert(load(store, crypto, 1, i) == State::Fault);
  assert(!begin(store, crypto, 1, i) && store.writes == 2);
  FakeStore broken; broken.readError=true;
  assert(!begin(broken, crypto, 1, i) && !broken.writes);
  broken.readError=false; broken.writeError=true;
  assert(!begin(broken, crypto, 1, i));
  broken.writeError=false; broken.corruptWrite=true;
  assert(!begin(broken, crypto, 1, i));
  assert(load(broken, crypto, 1, i) == State::Fault);
  FakeStore failed; crypto.good=false;
  assert(!begin(failed, crypto, 1, i) && !failed.writes);
  uint8_t bytes[2]{};
  assert(unhex("aB09", 4, bytes, 2) && bytes[0]==0xab && bytes[1]==9);
  assert(!unhex("aB0z", 4, bytes, 2) && !unhex("abc", 3, bytes, 2));
  erase(&i, sizeof i);
}
