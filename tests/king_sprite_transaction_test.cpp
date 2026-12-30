#include <cassert>
#include "king_native_text.h"

int main() {
  TFT_eSPI parent;
  king146::KingStage stage(&parent);
  stage.startWrite();
  stage.endWrite();
  assert(TFT_eSprite::physicalTransactions==0);
  // Ordinary TFT surfaces retain their transaction behavior.
  TFT_eSprite &physical=stage;
  physical.startWrite();
  physical.endWrite();
  assert(TFT_eSprite::physicalTransactions==2);
}
