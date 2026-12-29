#include "chieftain_growth.h"
#include <cassert>

int main() {
  using namespace chieftain;
  assert(sumPractice(1,2)==3 && sumPractice(UINT64_MAX,1)==UINT64_MAX);
  assert(practiceDuration(300,0)==300);
  assert(practiceDuration(600,10,10)<practiceDuration(600,10));
  assert(practiceDuration(300,10)<practiceDuration(300,1));
  assert(practiceDuration(300,1)<practiceDuration(300,0));
  assert(discount(10,2000)==1000 && discount(20,2000)-discount(10,2000)<1000);
  assert(discount(UINT64_MAX,2000)==1999);
  assert(practiceDuration(600,UINT64_MAX,UINT64_MAX)>=390);
  assert(practiceDuration(1,UINT64_MAX,UINT64_MAX)==1);
  for (uint64_t count=0;count<10000;++count) {
    assert(discount(count,2000)<=discount(count+1,2000));
    assert(practiceDuration(600,count,count)>=practiceDuration(600,count+1,count+1));
    const auto g=growth(count);
    assert(g.stars<=5 && g.tier<=4 && g.progress<=100);
    if(count>=625) assert(g.stars==5 && g.tier==4);
  }
  assert(growth(0).stars==0 && growth(1).stars==1);
  assert(growth(2).progress==33 && growth(4).stars==2);
  assert(growth(25).stars==5 && growth(25).tier==0);
  assert(growth(36).stars==1 && growth(36).tier==1);
  assert(growth(625).stars==5 && growth(625).tier==4 && growth(625).progress==0);
  assert(growth(650).progress>0 && growth(676).progress==0);
  assert(growth(UINT64_MAX).progress==100);
}
