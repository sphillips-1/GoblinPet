#include "rival_discovery.h"
#include <cassert>
#include <deque>
#include <vector>

// Test doubles only. No part of this implementation supplies cryptography.
struct Mock : rival_handshake::Crypto {
  uint8_t id; uint32_t counter = 0, ephemeralId = 0;
  explicit Mock(uint8_t i) : id(i) {}
  static void hash(const uint8_t *p, size_t n, uint8_t *out) {
    uint32_t h=2166136261u;
    for(size_t i=0;i<n;++i) h=(h^p[i])*16777619u;
    for(size_t i=0;i<32;++i) { h=(h^uint32_t(i))*16777619u; out[i]=uint8_t(h>>16); }
  }
  bool certificate(const uint8_t *p) override {
    return p && !memcmp(p,"GVC1",4) && p[11] && p[14]==p[11] && p[78]==0xa5;
  }
  bool random(uint8_t *p,size_t n) override {
    memset(p,0,n); if(n<8) return false;
    rival_envelope::write64(p,uint64_t(id)*1000000 + ++counter); return true;
  }
  bool sha256(const uint8_t *p,size_t n,uint8_t *out) override { hash(p,n,out); return true; }
  static void sig(uint8_t id,const uint8_t *d,uint8_t *out) {
    for(size_t i=0;i<64;++i) out[i]=d[i%32]^id^uint8_t(i);
  }
  bool sign(const uint8_t *d,uint8_t *out) override { sig(id,d,out); return true; }
  bool verify(const uint8_t *p,const uint8_t *d,const uint8_t *s) override {
    uint8_t e[64]; sig(p[1],d,e); return !memcmp(e,s,64);
  }
  bool ephemeral(uint8_t *p) override {
    ephemeralId=uint32_t(id)*1000000 + ++counter;
    memset(p,0,65); p[0]=4; rival_snapshot::write32(p+1,ephemeralId); return true;
  }
  bool ecdh(const uint8_t *p,uint8_t *out) override {
    if(!ephemeralId || p[0]!=4) return false;
    uint32_t other=rival_snapshot::read32(p+1); uint8_t pair[8];
    rival_snapshot::write32(pair,ephemeralId<other?ephemeralId:other);
    rival_snapshot::write32(pair+4,ephemeralId<other?other:ephemeralId);
    hash(pair,8,out); return true;
  }
  void clearEphemeral() override { ephemeralId=0; }
  bool hkdf(const uint8_t *s,size_t sn,const uint8_t *salt,size_t tn,
            const uint8_t *,size_t,uint8_t *out,size_t n) override {
    if(sn!=32 || tn!=32) return false;
    for(size_t i=0;i<n;++i) out[i]=s[i%32]^salt[i%32]^uint8_t(i);
    return true;
  }
  static bool mac(const uint8_t *k,size_t kn,const uint8_t *p,size_t n,uint8_t *out) {
    if(kn!=32) return false;
    uint8_t h[32]; hash(p,n,h); for(size_t i=0;i<32;++i) out[i]=h[i]^k[i]; return true;
  }
  bool hmac(const uint8_t *k,const uint8_t *p,size_t n,uint8_t *out) override {
    return mac(k,32,p,n,out);
  }
};
struct Packet { uint8_t from,to; std::vector<uint8_t> data; };
static std::deque<Packet> queue;
struct Node {
  uint8_t id; Mock a,b; rival_handshake::Crypto *crypto[2];
  rival_discovery::Coordinator<2> coordinator;
  uint8_t cert[142]{}; unsigned received=0, events=0;
  static void event(void *ctx,uint64_t peer,const rival_live::Event &e,uint32_t) {
    auto *self=static_cast<Node *>(ctx);
    assert(peer && e.transaction==42); ++self->events;
  }
  static bool send(void *ctx,const rival_discovery::Address &to,const uint8_t *p,size_t n) {
    auto *self=static_cast<Node *>(ctx);
    queue.push_back({self->id,to.bytes[0],std::vector<uint8_t>(p,p+n)}); return true;
  }
  explicit Node(uint8_t i):id(i),a(i),b(i),crypto{&a,&b},coordinator(crypto,send,this,Mock::mac) {
    memcpy(cert,"GVC1",4); cert[11]=i; cert[12]=i<=2?i:0;
    cert[13]=4; cert[14]=i; cert[78]=0xa5;
    assert(coordinator.begin(cert));
    coordinator.setEventReceiver(event,this);
  }
  static rival_discovery::Address address(uint8_t i) { return {{i,0,0,0,0,0}}; }
  rival_snapshot::Snapshot snapshot() const {
    rival_snapshot::Snapshot s; s.tribeId=id; s.revision=7;
    s.leaders[0].role=1; s.leaders[0].power=10; s.leaders[0].population=1; return s;
  }
  void receive(uint8_t from,const std::vector<uint8_t> &data,uint32_t now) {
    rival_snapshot::Snapshot s; uint64_t peer=0;
    if(coordinator.receive(address(from),data.data(),data.size(),now,s,peer)) {
      assert(peer==from && s.tribeId==from && s.revision==7); ++received;
    }
  }
};
int main() {
  Node a(1), b(2);
  uint8_t ad[rival_discovery::advertisementSize];
  assert(!rival_discovery::advertisement(a.cert,ad,sizeof ad-1));
  assert(rival_discovery::advertisement(a.cert,ad,sizeof ad));
  assert(rival_discovery::isAdvertisement(ad,sizeof ad));
  ad[5]=1; assert(!rival_discovery::isAdvertisement(ad,sizeof ad)); ad[5]=0;
  std::vector<uint8_t> stale;
  bool dropped[6]{};
  for(uint32_t now=0;now<12000;now+=100) {
    if(now%1000==0) {
      uint8_t wire[rival_discovery::advertisementSize];
      rival_discovery::advertisement(a.cert,wire,sizeof wire);
      b.receive(1,std::vector<uint8_t>(wire,wire+sizeof wire),now);
      rival_discovery::advertisement(b.cert,wire,sizeof wire);
      a.receive(2,std::vector<uint8_t>(wire,wire+sizeof wire),now);
      a.coordinator.sendSnapshot(2,a.snapshot(),now);
      b.coordinator.sendSnapshot(1,b.snapshot(),now);
    }
    a.coordinator.tick(now); b.coordinator.tick(now);
    while(!queue.empty()) {
      Packet p=queue.front(); queue.pop_front();
      unsigned kind=!memcmp(p.data.data(),"GVHS",4)?p.data[5]:5;
      if(!dropped[kind]) { dropped[kind]=true; continue; } // lose first of every stage
      if(kind==5 && p.from==1 && stale.empty()) stale=p.data;
      if(p.to==1) a.receive(p.from,p.data,now);
      if(p.to==2) b.receive(p.from,p.data,now);
    }
  }
  assert(a.received && b.received && !stale.empty());
  // Live events share the authenticated snapshot sequence and session.
  rival_live::Event offer;
  offer.transaction=42; offer.firstPower=80; offer.firstDie=3;
  assert(a.coordinator.sendEvent(2,offer,7,12000));
  assert(!queue.empty());
  Packet live=queue.front(); queue.pop_front();
  assert(live.from==1 && live.to==2);
  auto forged=live.data; forged.back()^=1;
  b.receive(1,forged,12000); b.receive(3,live.data,12000); assert(!b.events);
  b.receive(1,live.data,12000); assert(b.events==1);
  b.receive(1,live.data,12000); assert(b.events==1);
  unsigned count=b.received;
  b.receive(1,stale,12000); assert(b.received==count); // replay
  for(size_t i=0;i<stale.size();++i) {
    auto bad=stale; bad[i]^=1; b.receive(1,bad,12000); assert(b.received==count);
  }
  b.receive(3,stale,12000); assert(b.received==count); // address spoof
  a.coordinator.tick(20000); b.coordinator.tick(20000);
  assert(!a.coordinator.sendSnapshot(2,a.snapshot(),20000));
  b.receive(1,stale,20000); assert(b.received==count); // expired session
  // A copied, valid public certificate cannot complete proof of possession.
  assert(rival_discovery::advertisement(a.cert,ad,sizeof ad));
  b.receive(3,std::vector<uint8_t>(ad,ad+sizeof ad),21000);
  assert(!b.coordinator.sendSnapshot(1,b.snapshot(),21000));
  // A malformed certificate must not reserve the slot.
  ad[8+78]=0;
  a.coordinator.tick(40000); b.coordinator.tick(40000);
  b.receive(1,std::vector<uint8_t>(ad,ad+sizeof ad),40000);
  assert(!b.coordinator.sendSnapshot(1,b.snapshot(),40000));
  // Replayed public certificates from many radio addresses consume one slot
  // for that ID. A different real peer can still establish immediately.
  queue.clear();
  Node real(1), host(2), third(3);
  assert(rival_discovery::advertisement(real.cert,ad,sizeof ad));
  const std::vector<uint8_t> realAd(ad,ad+sizeof ad);
  for (uint8_t mac=10; mac<100; ++mac) host.receive(mac,realAd,0);
  bool injected=false, checkedReply=false;
  for (uint32_t now=0; now<10000; now+=100) {
    if (now%1000==0) {
      uint8_t wire[rival_discovery::advertisementSize];
      rival_discovery::advertisement(host.cert,wire,sizeof wire);
      third.receive(2,std::vector<uint8_t>(wire,wire+sizeof wire),now);
      rival_discovery::advertisement(third.cert,wire,sizeof wire);
      host.receive(3,std::vector<uint8_t>(wire,wire+sizeof wire),now);
      if (now>=3000) {
        rival_discovery::advertisement(host.cert,wire,sizeof wire);
        real.receive(2,std::vector<uint8_t>(wire,wire+sizeof wire),now);
        host.receive(1,realAd,now);
      }
      real.coordinator.sendSnapshot(2,real.snapshot(),now);
      host.coordinator.sendSnapshot(1,host.snapshot(),now);
      host.coordinator.sendSnapshot(3,host.snapshot(),now);
      third.coordinator.sendSnapshot(2,third.snapshot(),now);
    }
    real.coordinator.tick(now); host.coordinator.tick(now); third.coordinator.tick(now);
    while (!queue.empty()) {
      Packet p=queue.front(); queue.pop_front();
      if (p.data.size()>=6 && !memcmp(p.data.data(),"GVHS",4) &&
          p.data[5]==2 && p.to==1 && !injected) {
        // The source address and IDs match, but the signature is invalid.
        auto bad=p.data; bad.back()^=1;
        real.receive(2,bad,now); injected=true;
        real.receive(2,p.data,now);
        checkedReply=!queue.empty() && queue.back().data.size()>=6 &&
          !memcmp(queue.back().data.data(),"GVHS",4) && queue.back().data[5]==3;
        continue;
      }
      if (p.to==1) real.receive(p.from,p.data,now);
      if (p.to==2) host.receive(p.from,p.data,now);
      if (p.to==3) third.receive(p.from,p.data,now);
    }
  }
  assert(injected && checkedReply);
  assert(real.received && host.received && third.received);
  // Address changes cannot extend the original 15-second reservation.
  queue.clear();
  Node probe(2), copied(3), occupied(4), newcomer(5);
  assert(rival_discovery::advertisement(copied.cert,ad,sizeof ad));
  const std::vector<uint8_t> copiedAd(ad,ad+sizeof ad);
  probe.receive(10,copiedAd,0);
  for (uint32_t now=3000; now<=12000; now+=3000)
    probe.receive(uint8_t(10+now/3000),copiedAd,now);
  assert(rival_discovery::advertisement(occupied.cert,ad,sizeof ad));
  probe.receive(4,std::vector<uint8_t>(ad,ad+sizeof ad),14000);
  queue.clear();
  assert(rival_discovery::advertisement(newcomer.cert,ad,sizeof ad));
  probe.receive(5,std::vector<uint8_t>(ad,ad+sizeof ad),15000);
  assert(!queue.empty() && queue.back().to==5);
}
