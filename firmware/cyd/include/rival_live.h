#pragma once
#include "rival_live_wire.h"

namespace rival_live {
enum class Status : uint8_t { Idle, Incoming, Outgoing, Active, Result, Interrupted };
enum class Phase : uint8_t { Prepared, Committed, Confirmed };
struct View {
  Status status = Status::Idle;
  Mode mode = Mode::Friendly;
  uint64_t peer = 0, transaction = 0, secondSerial = 0;
  uint32_t firstPower = 0, secondPower = 0;
  uint8_t firstDie = 0, secondDie = 0, legend = 0;
  bool initiator = false, rejected = false;
  rival_challenge::Outcome outcome = rival_challenge::Outcome::Invalid;
};
using Sender = bool (*)(void *, uint64_t, const Event &, uint32_t);
using Checkpoint = bool (*)(void *, uint64_t, const Event &, bool, Phase);

class Session {
  View v{};
  Event offer{}, result{};
  Sender sender = nullptr;
  Checkpoint checkpoint = nullptr;
  void *senderCtx = nullptr, *checkpointCtx = nullptr;
  uint32_t started = 0, lastTx = 0;
  bool confirmed = false;
  struct Cache { uint64_t peer = 0; Event offer{}, result{}; bool responder = false, rejected = false, confirmed = false; uint32_t at = 0; } cache;
  static bool due(uint32_t now, uint32_t then, uint32_t interval) { return uint32_t(now-then)>=interval; }
  static Event kind(Event e, Kind k) { e.kind=k; return e; }
  bool send(uint64_t peer, const Event &e, uint32_t now) {
    lastTx=now; return sender && sender(senderCtx,peer,e,now);
  }
  bool durable(const Event &e, Phase p) {
    return e.mode != Mode::Cooperative || (checkpoint && checkpoint(checkpointCtx,v.peer,e,v.initiator,p));
  }
  void loadView(const Event &e) {
    v.mode=e.mode; v.transaction=e.transaction; v.secondSerial=e.secondSerial; v.legend=e.legend;
    v.firstPower=e.firstPower; v.secondPower=e.secondPower; v.firstDie=e.firstDie; v.secondDie=e.secondDie;
    rival_challenge::Snapshot s;
    if (e.mode != Mode::Cooperative && e.secondPower &&
        rival_challenge::freeze(e.mode==Mode::Friendly ? rival_challenge::Mode::Friendly : rival_challenge::Mode::Tribal,
          e.firstPower,e.secondPower,e.firstDie,e.secondDie,s)) v.outcome=rival_challenge::resolve(s);
  }
  void remember(bool rejected, uint32_t now) {
    cache.peer=v.peer; cache.offer=offer; cache.result=result; cache.responder=!v.initiator;
    cache.rejected=rejected; cache.confirmed=confirmed; cache.at=now;
  }
  void finish(uint32_t now) {
    v.status=Status::Result; loadView(result); confirmed=result.mode!=Mode::Cooperative; remember(false,now);
  }
public:
  void setSender(Sender f, void *ctx) { sender=f; senderCtx=ctx; }
  void setCheckpoint(Checkpoint f, void *ctx) { checkpoint=f; checkpointCtx=ctx; }
  const View &view() const { return v; }
  bool invite(uint64_t peer, Mode mode, uint64_t transaction, uint32_t power, uint8_t die,
              uint32_t now, uint8_t legend=0) {
    Event e{Kind::Invite,mode,transaction,power,0,die,0,0,legend};
    if (v.status!=Status::Idle || !peer || !valid(e) || !sender) return false;
    v=View{}; v.status=Status::Outgoing; v.peer=peer; v.initiator=true; offer=e; result=Event{};
    confirmed=false; loadView(e); started=now; send(peer,e,now); return true;
  }
  bool respond(bool accept, uint32_t power, uint8_t die, uint32_t now, uint64_t localSerial=0) {
    if (v.status!=Status::Incoming) return false;
    if (!accept) { send(v.peer,kind(offer,Kind::Reject),now); remember(true,now); v=View{}; return true; }
    Event e=kind(offer,Kind::Accept); e.secondPower=power; e.secondDie=die; e.secondSerial=localSerial;
    if (!valid(e) || !durable(e,Phase::Prepared)) return false;
    result=e; loadView(e); v.status=Status::Active; started=now; send(v.peer,e,now); return true;
  }
  bool cancel(uint32_t now) {
    if (v.status!=Status::Outgoing && v.status!=Status::Incoming) return false;
    if (v.status==Status::Outgoing && v.mode==Mode::Cooperative) return false;
    send(v.peer,kind(offer,v.initiator?Kind::Cancel:Kind::Reject),now);
    remember(true,now); v.status=Status::Interrupted; return true;
  }
  void dismiss() {
    if ((v.status==Status::Result && confirmed) ||
        (v.status==Status::Interrupted && (v.mode!=Mode::Cooperative || v.rejected ||
          (!v.initiator && !result.secondPower)))) v=View{};
  }
  bool retry(uint32_t now) {
    if (v.status!=Status::Interrupted || v.mode!=Mode::Cooperative) return false;
    if (!result.secondPower) {
      if (!v.initiator) return false;
      v.status=Status::Outgoing; started=now; send(v.peer,offer,now);
    } else {
      v.status=Status::Active; started=now;
      send(v.peer,kind(result,v.initiator?Kind::Commit:Kind::Accept),now);
    }
    return true;
  }
  bool restore(uint64_t peer, const Event &final, bool initiator, bool committed, uint32_t now,
               bool acknowledged=false) {
    if (v.status!=Status::Idle || !peer || final.mode!=Mode::Cooperative || !valid(final) ||
        (final.kind!=Kind::Accept && final.kind!=Kind::Commit && final.kind!=Kind::Ack)) return false;
    v=View{}; v.peer=peer; v.initiator=initiator; result=kind(final,Kind::Accept);
    offer=kind(final,Kind::Invite); offer.secondPower=0; offer.secondDie=0; offer.secondSerial=0;
    loadView(result); started=lastTx=now;
    if (committed) {
      finish(now); confirmed=acknowledged; remember(false,now);
      if (initiator && !confirmed) send(peer,kind(result,Kind::Confirm),now);
    }
    else { v.status=Status::Active; if (initiator) send(peer,kind(result,Kind::Commit),now); }
    return true;
  }
  void receive(uint64_t peer, const Event &e, uint32_t now) {
    if (!peer || !valid(e)) return;
    if (cache.peer==peer && !due(now,cache.at,60000) && sameOffer(cache.offer,e)) {
      if (cache.rejected && e.kind==Kind::Invite) { send(peer,kind(cache.offer,Kind::Reject),now); return; }
      if (!cache.rejected && sameResult(cache.result,e)) {
        if (cache.responder && e.kind==Kind::Commit) { send(peer,kind(cache.result,Kind::Ack),now); return; }
        if (!cache.responder && e.kind==Kind::Accept) { send(peer,kind(cache.result,Kind::Commit),now); return; }
        if (cache.responder && cache.confirmed && e.kind==Kind::Confirm) {
          send(peer,kind(cache.result,Kind::ConfirmAck),now); return;
        }
        if (!cache.responder && e.kind==Kind::Ack && cache.result.mode==Mode::Cooperative) {
          send(peer,kind(cache.result,Kind::Confirm),now); return;
        }
      }
      if (!cache.rejected && cache.responder && e.kind==Kind::Invite) {
        send(peer,kind(cache.result,Kind::Accept),now); return;
      }
    }
    if (e.kind==Kind::Invite) {
      if (v.status==Status::Idle) {
        v=View{}; v.status=Status::Incoming; v.peer=peer; offer=e; result=Event{};
        loadView(e); started=now; return;
      }
      if (v.peer==peer && sameOffer(offer,e)) {
        if (!v.initiator && (v.status==Status::Active || v.status==Status::Interrupted) && result.secondPower)
          send(peer,kind(result,Kind::Accept),now);
      } else send(peer,kind(e,Kind::Reject),now);
      return;
    }
    if (v.status==Status::Idle || v.peer!=peer || !sameOffer(offer,e)) return;
    if (((v.initiator && e.kind==Kind::Reject) || (!v.initiator && e.kind==Kind::Cancel)) &&
        (v.status==Status::Incoming || v.status==Status::Outgoing)) {
      remember(true,now); v.rejected=true; v.status=Status::Interrupted; return;
    }
    if (v.initiator && e.kind==Kind::Accept) {
      if (v.status==Status::Outgoing) {
        if (!durable(e,Phase::Prepared)) return;
        result=e; loadView(e); v.status=Status::Active; started=now;
      }
      if ((v.status==Status::Active || v.status==Status::Interrupted) && sameResult(result,e))
        send(peer,kind(result,Kind::Commit),now);
      return;
    }
    if (!sameResult(result,e)) return;
    if (v.status==Status::Result) {
      if (!v.initiator && e.kind==Kind::Commit) send(peer,kind(result,Kind::Ack),now);
      else if (v.initiator && e.kind==Kind::Ack && result.mode==Mode::Cooperative)
        send(peer,kind(result,Kind::Confirm),now);
      else if (!v.initiator && confirmed && e.kind==Kind::Confirm) {
        send(peer,kind(result,Kind::ConfirmAck),now); return;
      }
      else if (v.initiator && confirmed && e.kind==Kind::ConfirmAck) return;
      if (e.kind!=Kind::Confirm && e.kind!=Kind::ConfirmAck) return;
    }
    if (!v.initiator && e.kind==Kind::Commit && (v.status==Status::Active || v.status==Status::Interrupted)) {
      if (!durable(result,Phase::Committed)) return;
      finish(now); send(peer,kind(result,Kind::Ack),now);
    } else if (v.initiator && e.kind==Kind::Ack && (v.status==Status::Active || v.status==Status::Interrupted)) {
      if (durable(result,Phase::Committed)) {
        finish(now);
        if (result.mode==Mode::Cooperative) send(peer,kind(result,Kind::Confirm),now);
      }
    } else if (v.status==Status::Result && result.mode==Mode::Cooperative) {
      if (!v.initiator && e.kind==Kind::Confirm && durable(result,Phase::Confirmed)) {
        confirmed=true; remember(false,now); send(peer,kind(result,Kind::ConfirmAck),now);
      } else if (v.initiator && e.kind==Kind::ConfirmAck && durable(result,Phase::Confirmed)) {
        confirmed=true; remember(false,now);
      }
    }
  }
  void tick(uint32_t now) {
    if (cache.peer && due(now,cache.at,60000)) cache=Cache{};
    if (v.status==Status::Result) {
      if (v.initiator && !confirmed && result.mode==Mode::Cooperative && due(now,lastTx,700))
        send(v.peer,kind(result,Kind::Confirm),now);
      return;
    }
    if (v.status==Status::Idle || v.status==Status::Interrupted) return;
    if (due(now,started,v.status==Status::Active ? 15000 : 35000)) {
      v.status=Status::Interrupted; return;
    }
    if (!due(now,lastTx,700)) return;
    if (v.status==Status::Outgoing) send(v.peer,offer,now);
    else if (v.status==Status::Active) send(v.peer,kind(result,v.initiator?Kind::Commit:Kind::Accept),now);
  }
};
} // namespace rival_live
