#pragma once
#include "game_identity_device.h"
#include "rival_revision_nvs.h"

namespace game_identity {
inline void printHex(const uint8_t *p, size_t n) {
  static const char digits[] = "0123456789abcdef";
  for (size_t k = 0; k < n; ++k) {
    Serial.write(digits[p[k] >> 4]); Serial.write(digits[p[k] & 15]);
  }
}
// Reserve the revision store while the identity is still pending and cannot
// publish. A power loss before the final identity commit can safely retry.
inline bool installWithRevisions(NvsStore &store, Crypto &crypto, uint8_t seat,
                                 const uint8_t *ca, const uint8_t *cert) {
  Identity i;
  bool ok = load(store, crypto, seat, i) == State::Pending;
  if (ok) {
    memcpy(i.caPublic, ca, publicSize); memcpy(i.certificate, cert, certSize); i.ready = true;
    ok = structural(i, seat) && crypto.validate(i);
  }
  if (ok) {
    rival_revision::NvsStore revisionsStore;
    rival_revision::Allocator<rival_revision::NvsStore> revisions(revisionsStore);
    auto state = revisions.begin(i.id);
    if (state == rival_revision::State::Missing) ok = revisions.createForNewIdentity();
    else ok = state == rival_revision::State::Ready;
  }
  if (ok) ok = persist(store, crypto, seat, i);
  erase(&i, sizeof i); return ok;
}
// Called exclusively from the physical serial command parser. The command
// contains public material only. No private key is ever returned over serial.
inline void serialCommand(const String &line, uint8_t seat) {
  NvsStore store;
  Crypto crypto(hardwareRandom);
  if (line == "GV-ID1 BEGIN") {
    Identity i;
    uint8_t pub[publicSize]{};
    if (!begin(store, crypto, seat, i) || (!i.ready && !crypto.publicKey(i, pub))) {
      Serial.println("GV-ID1 ERROR");
    } else if (i.ready) {
      Serial.println("GV-ID1 READY");
    } else {
      uint8_t id[8]; putId(id, i.id);
      Serial.print("GV-ID1 CSR "); printHex(id, sizeof id); Serial.print(' ');
      printHex(&i.seat, 1); Serial.print(' '); printHex(pub, sizeof pub); Serial.println();
    }
    erase(&i, sizeof i); erase(pub, sizeof pub);
    return;
  }
  // Exact fixed lengths and one separator prevent truncation or extra fields.
  constexpr size_t prefix = 15, caHex = publicSize*2, certHex = certSize*2;
  uint8_t ca[publicSize]{}, cert[certSize]{};
  bool ok = line.length() == prefix + caHex + 1 + certHex &&
            line.startsWith("GV-ID1 INSTALL ") && line[prefix+caHex] == ' ' &&
            unhex(line.c_str()+prefix, caHex, ca, sizeof ca) &&
            unhex(line.c_str()+prefix+caHex+1, certHex, cert, sizeof cert) &&
            installWithRevisions(store, crypto, seat, ca, cert);
  Serial.println(ok ? "GV-ID1 READY" : "GV-ID1 ERROR");
  erase(ca, sizeof ca); erase(cert, sizeof cert);
}
}
