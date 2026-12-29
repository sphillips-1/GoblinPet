#include "chieftain_training.h"
#include "chieftain_equipment.h"
#include <cassert>
#include <cstring>

int main() {
  using namespace chieftain;
  assert(equipment(0)==Equipment::Original);
  assert(equipment(1)==Equipment::Bronze && equipment(3)==Equipment::Bronze);
  assert(equipment(4)==Equipment::Iron && equipment(8)==Equipment::Iron);
  assert(equipment(9)==Equipment::Crown && equipment(24)==Equipment::Crown);
  assert(equipment(25)==Equipment::Gold && equipment(UINT64_MAX)==Equipment::Gold);
  for(unsigned i=0;i<=4;++i) assert(strlen(equipmentName(Equipment(i)))>0);
  // All activities contribute through the same persisted progression; no
  // partial credit, separate tier or final cosmetic cap on growth.
  State state;
  state.practice=1; state.mentoring=2; state.duelCredit=3; state.warCredit=1;
  assert(state.leaderPractice()==4 && equipment(state.leaderPractice())==Equipment::Iron);
  state.practice=25; state.mentoring=0; state.duelCredit=0; state.warCredit=0;
  const auto duration=practiceDuration(300,state.leaderPractice());
  const auto power=playerPower(state.leaderPractice(),0,0);
  state.practice=100;
  assert(equipment(state.leaderPractice())==Equipment::Gold);
  assert(practiceDuration(300,state.leaderPractice())<duration);
  assert(playerPower(state.leaderPractice(),0,0)>power);
  for(unsigned seat=1;seat<=2;++seat) {
    uint8_t data[recordSize]; encode(state,seat,123,data);
    State restored;
    assert(decode(data,sizeof data,seat,123,restored));
    assert(restored.leaderPractice()==state.leaderPractice());
    assert(equipment(restored.leaderPractice())==Equipment::Gold);
  }
}
