#include "radio_wire.h"
#include <assert.h>
#include <initializer_list>
#include <string.h>

using namespace radio_wire;
int main() {
  const uint8_t peer[6] = {1,2,3,4,5,6}, stranger[6] = {6,5,4,3,2,1};
  uint8_t bytes[251] = {};
  bytes[16] = 1;
  assert(classify(peer, peer, bytes, 20) == Route::Legacy);
  assert(classify(stranger, peer, bytes, 20) == Route::Drop);
  assert(classify(peer, nullptr, bytes, 20) == Route::Drop);
  bytes[16] = 2;
  assert(classify(peer, peer, bytes, 20) == Route::Drop);
  for (const char *magic : {"GVAD", "GVHS", "GVAE", "GVLE"}) {
    memcpy(bytes, magic, 4);
    assert(classify(stranger, peer, bytes, 7) == Route::Drop);
    assert(classify(stranger, peer, bytes, 8) == Route::Rival);
    assert(classify(stranger, peer, bytes, 250) == Route::Rival);
    assert(classify(stranger, peer, bytes, 251) == Route::Drop);
  }
  assert(classify(nullptr, peer, bytes, 8) == Route::Drop);
  assert(classify(peer, peer, nullptr, 8) == Route::Drop);
  assert(classify(peer, peer, bytes, 0) == Route::Drop);
  memcpy(bytes, "NONE", 4);
  assert(classify(stranger, peer, bytes, 140) == Route::Drop);
}
