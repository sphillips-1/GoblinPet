// Synthetic decoder tests: no purchased sprite sheets, firmware binaries or SD card.
#include "art_card_fixture.h"
#include <vector>

static void append(std::vector<uint8_t> &v, unsigned n, unsigned frames,
                   unsigned feet, unsigned top, unsigned height) {
  v.push_back(frames); v.push_back(feet); v.push_back(top); v.push_back(height);
  for (unsigned i=0;i<4;++i) v.push_back((n>>(8*i))&255);
  v.resize(v.size()+n, 0);
}
static std::vector<uint8_t> synthetic() {
  // Valid format with blank leader pixels and minimal one-frame strips.
  constexpr size_t leaders=4+30*(37*29+62*48);
  std::vector<uint8_t> v(leaders,0);
  memcpy(v.data(),"ANI1",4);
  for(int i=0;i<18;++i) append(v,2*36*38,1,0,0,38);
  for(int i=0;i<18;++i) append(v,2*(100+1),1,0,0,100);
  for(int i=0;i<18+11;++i) append(v,2*(1+1),1,0,0,1);
  v.insert(v.end(),{'A','T','K','1'});
  constexpr uint8_t counts[]={1,1,2,2,1,1,2,0,3,2,2,2,2,1,2,2,2,2};
  for(unsigned i=0;i<18;++i) for(unsigned j=1;j<=counts[i];++j){
    const uint8_t item[]={uint8_t(i),uint8_t(j),1,0,0,1,1,0,0,0};
    v.insert(v.end(),item,item+sizeof item);
  }
  return v;
}
int main(){
  auto bytes=synthetic();
  artAnimation::Cache c{};
  assert(artAnimation::parse(bytes.data(),bytes.size(),c));
  assert(c.ant&&c.cat&&c.walk[0].height==38&&c.primary[0].height==100);
  assert(artAnimation::validAlternates(c.alternate,c.bytes,true));
  assert(!artAnimation::validAlternates(c.alternate,4,true));
  assert(artAnimation::validAlternates(c.alternate,4,false));
  assert(!artAnimation::validAlternates(c.alternate,5,false));
  assert(!artAnimation::parse(bytes.data(),bytes.size()-1,c));
  bytes[0]='X'; assert(!artAnimation::parse(bytes.data(),bytes.size(),c)); bytes[0]='A';
  // Walk strip frame count of zero and truncated strip metadata are rejected.
  constexpr size_t leaders=4+30*(37*29+62*48);
  bytes[leaders]=0; assert(!artAnimation::parse(bytes.data(),bytes.size(),c)); bytes[leaders]=1;
  assert(!artAnimation::parse(bytes.data(),leaders+3,c));
  const uint8_t *p=bytes.data()+leaders;
  size_t remaining=bytes.size()-leaders;
  artAnimation::Strip s{};
  assert(artAnimation::strip(p,remaining,s,true));
  // Invalid row offsets in a non-walk strip.
  uint8_t invalid[]={1,0,0,1,4,0,0,0,2,0,0,0};
  p=invalid; remaining=sizeof invalid; assert(!artAnimation::strip(p,remaining,s));
  File f{bytes.data(),bytes.size()};
  assert(artAnimation::validate(f,0,bytes.size()));
  f.pos=0; refuseAllocation=true;
  assert(!artAnimation::validate(f,0,bytes.size())); refuseAllocation=false;
  assert(!artAnimation::validate(f,0,0));
  assert(!artAnimation::validate(f,0,bytes.size()+1));
  assert(!artAnimation::validate(f,0,2u*1024*1024+1));
  puts("Synthetic animation format tests passed");
}
