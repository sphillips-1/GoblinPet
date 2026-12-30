#include "rival_live.h"
#include <cassert>

using namespace rival_live;
struct Node {
  Session session;
  Event last{};
  uint64_t destination=0;
  unsigned sends=0, prepared=0, committed=0, confirmed=0;
  bool failPrepare=false, failCommit=false, failConfirm=false;
  static bool send(void *ctx,uint64_t peer,const Event &e,uint32_t) {
    auto &n=*static_cast<Node *>(ctx); n.destination=peer; n.last=e; ++n.sends; return true;
  }
  static bool checkpoint(void *ctx,uint64_t,const Event &,bool,Phase phase) {
    auto &n=*static_cast<Node *>(ctx);
    if (phase==Phase::Prepared) { if (n.failPrepare) return false; ++n.prepared; }
    else if (phase==Phase::Committed) { if (n.failCommit) return false; ++n.committed; }
    else { if (n.failConfirm) return false; ++n.confirmed; }
    return true;
  }
  Node() { session.setSender(send,this); session.setCheckpoint(checkpoint,this); }
};

static void cooperativeLossAndRecovery() {
  Node a,b;
  assert(a.session.invite(2,Mode::Cooperative,101,100,2,0,1));
  assert(a.last.kind==Kind::Invite && a.destination==2);
  b.session.receive(1,a.last,1);
  assert(b.session.view().status==Status::Incoming);
  b.failPrepare=true;
  assert(!b.session.respond(true,120,4,2,202));
  assert(b.session.view().status==Status::Incoming && !b.sends);
  b.failPrepare=false;
  assert(b.session.respond(true,120,4,3,202));
  assert(b.prepared==1 && b.last.kind==Kind::Accept);
  // Drop the first accept. The responder retries the frozen result.
  b.session.tick(703);
  assert(b.sends==2 && b.last.kind==Kind::Accept && b.prepared==1);
  a.failPrepare=true; a.session.receive(2,b.last,704);
  assert(a.session.view().status==Status::Outgoing);
  a.failPrepare=false; a.session.receive(2,b.last,705);
  assert(a.prepared==1 && a.last.kind==Kind::Commit);
  b.failCommit=true; b.session.receive(1,a.last,706);
  assert(b.session.view().status==Status::Active && !b.committed);
  b.failCommit=false; b.session.receive(1,a.last,707);
  assert(b.committed==1 && b.last.kind==Kind::Ack && b.session.view().status==Status::Result);
  // Drop the first acknowledgment and deliver the repeated commit.
  a.session.tick(1405); assert(a.last.kind==Kind::Commit);
  b.session.receive(1,a.last,1406);
  assert(b.committed==1 && b.last.kind==Kind::Ack);
  a.failCommit=true; a.session.receive(2,b.last,1407);
  assert(a.session.view().status==Status::Active);
  Event ack=b.last;
  a.failCommit=false; a.session.receive(2,ack,1408);
  assert(a.committed==1 && a.session.view().status==Status::Result);
  assert(a.session.view().secondSerial==202 && b.session.view().secondSerial==202);
  assert(a.last.kind==Kind::Confirm);
  b.session.receive(1,a.last,1409); assert(b.confirmed==1 && b.last.kind==Kind::ConfirmAck);
  a.session.receive(2,b.last,1410); assert(a.confirmed==1);
  a.session.receive(2,ack,1411); assert(a.committed==1);
  // A rebooted responder restores its committed result and acknowledges again.
  Event final=ack;
  Node reboot;
  assert(reboot.session.restore(1,final,false,true,2000));
  Event commit=final; commit.kind=Kind::Commit;
  reboot.session.receive(1,commit,2001);
  assert(reboot.last.kind==Kind::Ack && !reboot.committed);
}

static void challengeAndOrdering() {
  Node a,b;
  assert(a.session.invite(2,Mode::Friendly,301,100,2,UINT32_MAX-100));
  Event invite=a.last;
  b.session.receive(1,invite,UINT32_MAX-90);
  assert(b.session.view().status==Status::Incoming);
  assert(b.session.respond(true,200,5,UINT32_MAX-80));
  Event accept=b.last, altered=accept; altered.transaction++;
  a.session.receive(2,altered,1);
  assert(a.session.view().status==Status::Outgoing);
  a.session.receive(2,accept,2); assert(a.last.kind==Kind::Commit);
  b.session.receive(1,a.last,3); assert(b.last.kind==Kind::Ack);
  a.session.receive(2,b.last,4);
  assert(a.session.view().status==Status::Result && b.session.view().status==Status::Result);
  assert(a.session.view().outcome==rival_challenge::Outcome::Second);
  assert(!a.prepared && !a.committed && !b.prepared && !b.committed);
  a.session.dismiss(); assert(a.session.view().status==Status::Idle);
  Node c; assert(c.session.invite(2,Mode::Tribal,302,100,1,UINT32_MAX-100));
  c.session.tick(700); assert(c.sends==2);
  c.session.tick(35000); assert(c.session.view().status==Status::Interrupted);
  c.session.dismiss(); assert(c.session.view().status==Status::Idle);
}

static void rebootAndConfirmationLoss() {
  Event accepted{Kind::Accept,Mode::Cooperative,444,100,120,1,6,555,2};
  Node a,b;
  // Both devices reboot after Prepared. Either may start sending first.
  assert(a.session.restore(2,accepted,true,false,100));
  assert(b.session.restore(1,accepted,false,false,101));
  assert(a.last.kind==Kind::Commit);
  b.session.receive(1,a.last,102);
  assert(b.committed==1 && b.last.kind==Kind::Ack);
  // Reboot the responder after its commit and before acknowledgment delivery.
  Node restartedB;
  assert(restartedB.session.restore(1,accepted,false,true,103));
  restartedB.session.receive(1,a.last,104);
  assert(restartedB.last.kind==Kind::Ack && !restartedB.committed);
  a.session.receive(2,restartedB.last,105);
  assert(a.committed==1 && a.last.kind==Kind::Confirm);
  // Neither side can dismiss an unconfirmed cooperative result.
  a.session.dismiss(); assert(a.session.view().status==Status::Result);
  a.session.tick(805); assert(a.last.kind==Kind::Confirm);
  restartedB.failConfirm=true;
  restartedB.session.receive(1,a.last,806); assert(!restartedB.confirmed);
  restartedB.failConfirm=false;
  restartedB.session.receive(1,a.last,807);
  assert(restartedB.confirmed==1 && restartedB.last.kind==Kind::ConfirmAck);
  unsigned sends=restartedB.sends;
  restartedB.session.receive(1,a.last,808);
  assert(restartedB.confirmed==1 && restartedB.sends==sends+1);
  // The visible result may outlive the short duplicate-response cache.
  sends=restartedB.sends;
  restartedB.session.receive(1,a.last,61000);
  assert(restartedB.confirmed==1 && restartedB.sends==sends+1);
  // Drop ConfirmAck, then simulate the initiator rebooting from its commit.
  Node restartedA;
  assert(restartedA.session.restore(2,accepted,true,true,808));
  assert(restartedA.last.kind==Kind::Confirm);
  restartedB.session.receive(1,restartedA.last,809);
  assert(restartedB.confirmed==1 && restartedB.last.kind==Kind::ConfirmAck);
  restartedA.failConfirm=true;
  restartedA.session.receive(2,restartedB.last,810); assert(!restartedA.confirmed);
  restartedA.failConfirm=false;
  restartedA.session.receive(2,restartedB.last,811); assert(restartedA.confirmed==1);
  restartedA.session.dismiss(); assert(restartedA.session.view().status==Status::Idle);
  restartedB.session.dismiss(); assert(restartedB.session.view().status==Status::Idle);
  // Duplicate confirmation after dismissal is acknowledged without a new commit.
  restartedB.session.receive(1,restartedA.last,812);
  assert(restartedB.last.kind==Kind::ConfirmAck && restartedB.confirmed==1);
}

int main() { cooperativeLossAndRecovery(); challengeAndOrdering(); rebootAndConfirmationLoss(); }
