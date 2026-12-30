#include "rival_session.h"
#include <cassert>
#include <cstdint>

using namespace rival_session;

int main() {
  Table<2> peers;
  Frame hello{7, 0, 44, 1, 9};
  assert(!peers.provision(0));
  assert(peers.provision(7));
  assert(peers.provision(7));
  assert(peers.provision(8));
  assert(!peers.provision(9));
  assert(!peers.begin(9, 123, 10));
  assert(!peers.begin(7, 0, 10));
  assert(peers.begin(7, 123, 10));
  assert(!peers.begin(7, 123, 11));
  assert(peers.localNonce(7) == 123);
  assert(peers.accept(0, hello, 11) == Result::Rejected);
  assert(peers.accept(8, hello, 11) == Result::Rejected);
  assert(peers.accept(7, hello, 11) == Result::Hello);
  assert(!peers.live(7, 11) && peers.remoteNonce(7) == 0);

  Frame frame{7, 123, 44, 2, 9};
  Frame bad = frame;
  bad.senderNonce = 0;
  assert(peers.accept(7, bad, 12) == Result::Rejected);
  bad = frame; bad.sequence = 0;
  assert(peers.accept(7, bad, 12) == Result::Rejected);
  bad = frame; bad.echoNonce = 12;
  assert(peers.accept(7, bad, 12) == Result::Rejected);
  bad = frame; bad.senderNonce = 123;
  assert(peers.accept(7, bad, 12) == Result::Rejected);
  assert(peers.accept(7, frame, 13) == Result::Accepted);
  assert(peers.live(7, 14) && peers.remoteNonce(7) == 44);
  assert(peers.accept(7, frame, 14) == Result::Rejected);
  assert(peers.accept(7, hello, 15) == Result::Hello); // lost echo retry
  bad = hello; bad.senderNonce = 45;
  assert(peers.accept(7, bad, 15) == Result::Rejected);
  bad = frame; bad.sequence = 3; bad.senderNonce = 45;
  assert(peers.accept(7, bad, 15) == Result::Rejected);
  bad = frame; bad.sequence = 3; bad.revision = 8;
  assert(peers.accept(7, bad, 15) == Result::Rejected);
  frame.sequence = 3; frame.revision = 10;
  assert(peers.accept(7, frame, 16) == Result::Accepted);
  frame.sequence = 4;
  assert(peers.accept(7, frame, 17) == Result::Accepted); // heartbeat
  assert(peers.live(7, 5016));
  assert(!peers.live(7, 5017));
  assert(peers.accept(7, frame, 5017) == Result::Rejected);
  assert(peers.localNonce(7) == 0);
  assert(!peers.begin(7, 123, 5018));
  assert(peers.begin(7, 124, 5018));
  assert(peers.accept(7, frame, 5019) == Result::Rejected); // old session
  frame.echoNonce = 124; frame.senderNonce = 45; frame.sequence = 1;
  frame.revision = 9;
  assert(peers.accept(7, frame, 5019) == Result::Rejected); // rollback
  frame.revision = 10;
  assert(peers.accept(7, frame, 5019) == Result::Accepted);
  assert(peers.close(7) && !peers.live(7, 5020));
  assert(!peers.close(1234));

  // Unsigned subtraction handles a single millisecond rollover.
  assert(peers.begin(8, 200, UINT32_MAX - 100));
  Frame other{8, 200, 300, UINT32_MAX, 0};
  assert(peers.accept(8, other, UINT32_MAX - 90) == Result::Accepted);
  other.sequence = 1;
  assert(peers.accept(8, other, 1) == Result::Rejected); // no sequence wrap
  assert(peers.live(8, 1));
  peers.expire(4910);
  assert(!peers.live(8, 4910) && peers.localNonce(8) == 0);
  assert(peers.revoke(8));
  assert(!peers.revoke(8));
  assert(peers.provision(9));
  assert(!peers.live(9, 1) && peers.remoteNonce(9) == 0);
}
