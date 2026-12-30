#pragma once
#include "rival_revision_nvs.h"
#include "rival_live.h"
// Included by camp_client after localCamp and Nearby declarations. All calls
// run on the game loop. The radio callback only copies into bounded queues.
namespace rival_runtime {
constexpr size_t peerCapacity = 2;
constexpr uint32_t publishMs = 1000, advertiseMs = 2000, retryMs = 5000;
struct Remote {
  uint64_t id = 0;
  uint32_t seen = 0;
  rival_snapshot::Snapshot snapshot;
};
class Runtime {
  rival_crypto_device::Adapter crypto0{uint8_t(campSeat)}, crypto1{uint8_t(campSeat)};
  rival_handshake::Crypto *crypto[peerCapacity]{&crypto0, &crypto1};
  rival_discovery::Coordinator<peerCapacity> coordinator{crypto, sendPacket, this,
    rival_crypto_device::Adapter::hmacSha256};
  rival_revision::NvsStore revisionStore;
  rival_revision::Allocator<rival_revision::NvsStore> revisions{revisionStore};
  rival_runtime_policy::Projection projection;
  rival_runtime_policy::LinkGuard guard;
  rival_discovery::Address peers[peerCapacity]{};
  bool used[peerCapacity]{}, broadcastAdded = false, identityLoaded = false;
  uint8_t cert[rival_handshake::certificateSize]{};
  uint64_t identity = 0;
  uint32_t lastAttempt = 0, lastAd = 0, lastPublish = 0;
  uint32_t publishedRevision = 0;
  struct Incoming { uint64_t peer = 0; rival_live::Event event{}; };
  Incoming events[4]{};
  size_t eventHead = 0, eventCount = 0;
  Remote remotes[peerCapacity];
  static void receiveEvent(void *ctx, uint64_t peer, const rival_live::Event &event, uint32_t) {
    auto &r=*static_cast<Runtime *>(ctx);
    if (r.eventCount==4) return;
    auto &entry=r.events[(r.eventHead+r.eventCount)%4];
    entry.peer=peer; entry.event=event; ++r.eventCount;
  }
  static const uint8_t *broadcast() {
    static const uint8_t mac[6]{0xff,0xff,0xff,0xff,0xff,0xff}; return mac;
  }
  static bool sendPacket(void *ctx, const rival_discovery::Address &to, const uint8_t *p, size_t n) {
    return static_cast<Runtime *>(ctx)->unicast(to,p,n);
  }
  bool unicast(const rival_discovery::Address &to, const uint8_t *p, size_t n) {
    for (size_t i=0;i<peerCapacity;++i)
      if (used[i] && rival_discovery::same(peers[i],to)) return radio_transport::send(to.bytes,p,n);
    for (size_t i=0;i<peerCapacity;++i) if (!used[i]) {
      if (!radio_transport::addPeer(to.bytes)) return false;
      peers[i]=to; used[i]=true;
      return radio_transport::send(to.bytes,p,n);
    }
    return false;
  }
  void releaseUnused() {
    for (size_t i=0;i<peerCapacity;++i) if (used[i] && !coordinator.usesAddress(peers[i])) {
      radio_transport::removePeer(peers[i].bytes); used[i]=false;
    }
  }
  void remember(uint64_t id, const rival_snapshot::Snapshot &s, uint32_t now) {
    size_t target=peerCapacity;
    for (size_t i=0;i<peerCapacity;++i) {
      if (remotes[i].id==id) { target=i; break; }
      if (!remotes[i].id && target==peerCapacity) target=i;
    }
    if (target==peerCapacity) return;
    remotes[target].id=id; remotes[target].seen=now; remotes[target].snapshot=s;
  }
  bool loadIdentity() {
    game_identity::Device device{uint8_t(campSeat)};
    if (!device.certificate(cert)) return false;
    identity=game_identity::getId(cert+4);
    if (!identity || revisions.begin(identity)!=rival_revision::State::Ready) return false;
    identityLoaded=true; return true;
  }
public:
  void invalidate() {
    if (!guard.active) return;
    coordinator.end();
    for (size_t i=0;i<peerCapacity;++i) {
      if (used[i]) radio_transport::removePeer(peers[i].bytes);
      used[i]=false; remotes[i]=Remote{};
    }
    if (broadcastAdded) radio_transport::removePeer(broadcast());
    broadcastAdded=false; publishedRevision=0; eventHead=eventCount=0; guard.clear();
  }
  void service(bool suspended, uint32_t now) {
    bool eligible=!suspended && !localCamp::blocked &&
      localCamp::saveMode==chief_activation::Mode::Active &&
      localCamp::activation.training.ready() && WiFi.status()==WL_CONNECTED;
    int channel=eligible ? int(WiFi.channel()) : 0;
    if (!channel) eligible=false;
    if (guard.changed(eligible,radio_transport::active(),radio_transport::generation(),channel)) invalidate();
    if (!eligible) return;
    if (!guard.active) {
      if (!rival_runtime_policy::due(now,lastAttempt,retryMs)) return;
      lastAttempt=now;
      if ((!identityLoaded && !loadIdentity()) || !radio_transport::begin(nearby::other)) return;
      if (!radio_transport::addPeer(broadcast())) return;
      broadcastAdded=true;
      if (!coordinator.begin(cert)) { radio_transport::removePeer(broadcast()); broadcastAdded=false; return; }
      coordinator.setEventReceiver(receiveEvent,this);
      guard.start(radio_transport::generation(),channel);
      lastAd=now-advertiseMs; lastPublish=now-publishMs;
    }
    coordinator.tick(now); releaseUnused();
    for (size_t i=0;i<peerCapacity;++i)
      if (remotes[i].id && rival_runtime_policy::due(now,remotes[i].seen,rival_session::Table<1>::timeoutMs))
        remotes[i]=Remote{};
    radio_wire::Datagram packet;
    for (unsigned i=0;i<4 && radio_transport::pollRival(packet);++i) {
      if (!rival_runtime_policy::unicastSource(packet.mac)) continue;
      rival_discovery::Address address{}; memcpy(address.bytes,packet.mac,sizeof address.bytes);
      rival_snapshot::Snapshot snapshot; uint64_t peer=0;
      if (coordinator.receive(address,packet.data,packet.size,now,snapshot,peer)) remember(peer,snapshot,now);
    }
    releaseUnused();
    if (rival_runtime_policy::due(now,lastAd,advertiseMs)) {
      lastAd=now; uint8_t ad[rival_discovery::advertisementSize];
      if (rival_discovery::advertisement(cert,ad,sizeof ad)) radio_transport::send(broadcast(),ad,sizeof ad);
    }
    if (rival_runtime_policy::due(now,lastPublish,publishMs)) {
      lastPublish=now; rival_snapshot::Snapshot source, published;
      if (rival_projection::build(localCamp::activation.training,identity,1,source) &&
          projection.update(source,revisions,published)) {
        publishedRevision=published.revision; coordinator.publish(published,now);
      }
      else if (revisions.state()!=rival_revision::State::Ready) {
        identityLoaded=false; invalidate(); lastAttempt=now;
      }
    }
  }
  bool snapshot(uint64_t id, uint32_t now, rival_snapshot::Snapshot &out) const {
    if (!guard.active) return false;
    for (const auto &r : remotes) if (r.id==id && id &&
        !rival_runtime_policy::due(now,r.seen,rival_session::Table<1>::timeoutMs)) {
      out=r.snapshot; return true;
    }
    return false;
  }
  bool peerAt(size_t index, uint32_t now, Remote &out) const {
    if (!guard.active) return false;
    for (const auto &r : remotes) if (r.id &&
        !rival_runtime_policy::due(now,r.seen,rival_session::Table<1>::timeoutMs)) {
      if (!index--) { out=r; return true; }
    }
    return false;
  }
  bool sendEvent(uint64_t peer, const rival_live::Event &event, uint32_t now) {
    return guard.active && publishedRevision && coordinator.sendEvent(peer,event,publishedRevision,now);
  }
  bool pollEvent(uint64_t &peer, rival_live::Event &event) {
    if (!eventCount) return false;
    const auto &e=events[eventHead]; peer=e.peer; event=e.event;
    eventHead=(eventHead+1)%4; --eventCount; return true;
  }
};
inline Runtime &instance() { static Runtime r; return r; }
inline void invalidate() { instance().invalidate(); }
inline void service(bool suspended, uint32_t now) { instance().service(suspended,now); }
}
