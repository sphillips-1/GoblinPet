#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "king_game_view.h"
#include "activity_ota.h"
#include "chieftain_activation.h"

struct Memory : save_migration::Store {
  std::map<std::string,std::vector<uint8_t>> data;
  save_migration::Read read(const char *key,uint8_t *out,size_t cap,size_t &n) override {
    auto it=data.find(key);
    if(it==data.end()) { n=0; return save_migration::Read::Missing; }
    n=it->second.size();
    if(n>cap) return save_migration::Read::Error;
    memcpy(out,it->second.data(),n);
    return save_migration::Read::Found;
  }
  bool write(const char *key,const uint8_t *p,size_t n) override {
    data[key]={p,p+n};
    return true;
  }
};

int main() {
  using namespace kingGameView;
  assert(index(x-1,y)<0 && index(x,y-1)<0);
  assert(index(x+width,y)<0 && index(x,y+height)<0);
  assert(index(x,y)==0);
  assert(index(x+width-1,y+height-1)==238*320+318);
  for(int v=y;v<y+height;v++) for(int u=x;u<x+width;u++) {
    int i=index(u,v);
    assert(i>=0 && i<320*240);
  }
  Memory db;
  tribe::Save save;
  int bank=-1;
  assert(chief_activation::loadLegacy(db,3,save,bank,true));
  assert(save.leader==3 && save.valid(3) && !save.valid(1) && !save.valid(2));
  assert(!chief_activation::loadLegacy(db,1,save,bank,false));
  assert(chief_activation::loadLegacy(db,3,save,bank,false));
  danger::Event event; event.finish();
  assert(save.depart(0));
  save.checksum=save.digest();
  assert(activity_ota::checkpoint(db,save,event,300,100,100));
  activity_ota::Elapsed elapsed;
  assert(activity_ota::restore(db,save,event,elapsed)==activity_ota::Restore::Restored);
  assert(elapsed.journey==200);
}
