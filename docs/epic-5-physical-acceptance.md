# Epic 5 physical acceptance

Track this checklist in Beads `gp-tnp.6`. Keep the task open until both LCD-2
devices have passed the applicable checks on an explicitly authorized release.
Host simulations and synthetic or private firmware builds are useful evidence
for their respective layers. Neither establishes physical acceptance.

## Preparation

- Record the source SHA, approved release run and image fingerprints, Ant/Cat
  board assignments, test date, and tester. Keep secrets, private keys, raw
  saves and Wi-Fi credentials out of the record.
- Follow the [deployment runbook](deployment.md) for the separately authorized release.
  Verify healthy saves, identity and OTA status on each device before and after
  the release. Preserve the existing game save and OTA namespaces.
- Follow [owner enrollment](epic-5-owner-enrollment.md) over physically
  controlled USB. Verify each board's assigned seat and public fingerprint
  independently. Keep the owner signing key offline. Confirm both devices have
  distinct certified identities and report `GV-ID1 READY` after enrollment.
  Do not erase an existing identity or revision store to recover a failure.
- Use activated tribes with chosen chiefs and completed prerequisite training.
  Confirm both devices connect to the same Wi-Fi station channel. Record the
  channel and baseline save state. Choose test times outside sleep hours, or
  account for the existing sleep behavior.

## Discovery and transport

| Check | Expected result | Evidence |
| --- | --- | --- |
| Both enrolled devices online | Each receives the other's fresh, authenticated snapshot when eligible. No raw save or credentials are exchanged. | Record device observations or approved diagnostic evidence on both boards. |
| Unenrolled or invalid identity | No authenticated remote snapshot or playable invitation is accepted. | Record rejection and unchanged local save. Use host tests for malformed/replayed traffic unless a separately approved test fixture exists. |
| Stop one device or disconnect Wi-Fi | Remote data expires after the freshness timeout. Reconnection establishes a new session and restores fresh data without changing either save. | Record expiry and recovery in each direction. |
| Different station channels, then restore | No cross-channel discovery is expected. Restoring a shared channel allows rediscovery. | Record both channels and observed recovery. Avoid changing a shared network without authorization. |
| Portal, radio restart and artwork maintenance | Existing sessions and cached snapshots are invalidated. Normal discovery resumes after eligibility returns. | Record before/after behavior and verify existing Nearby operation still works. |
| Reboot during snapshot changes | Publication resumes with a new reserved revision and no revision rollback. | Compare approved diagnostics across reboot. Capture only public revision information. |
| Interrupted enrollment or revision reservation | A pending new identity can retry safely. Missing, corrupt or mismatched reserves for an existing identity fail closed. | Use an authorized spare/test fixture for fault injection. Preserve live identities and saves. Record recovery and any untested cases. |
| Signed OTA | The independent authorized OTA flow remains available and preserves the save, identity and revision reserve through reboot. Rival sessions restart afterward. | Record the approved release run and signed post-reboot health checks. Never include OTA keys. |

Measure free heap and responsiveness during repeated discovery, normal play,
and maintenance where existing diagnostics permit. Watch for radio peer
capacity errors and reboot loops. Physical flash extraction protection and
identity revocation/rotation are outside the current implementation.

## Gameplay after interaction and co-op integration

- [ ] From either board, open a fresh rival and choose Friendly or Tribal.
  Verify both participants agree, see the same frozen outcome, and can cancel
  safely. Friendly normalizes strength. Tribal uses actual strength. Neither
  creates lasting injuries or alters followers.
- [ ] Exercise idle, training, mentoring and standing patrol assignments.
  Confirm all four warbands pause and resume correctly, preserving membership
  and remaining work. Active combat, recovery and mandatory encounters must
  finish before a rally begins.
- [ ] Disconnect or reboot at each invitation, rally and result boundary.
  Verify the saved checkpoint permits safe resumption and repeated delivery
  cannot reroll a result or repeat a state change. Record any scenario that
  cannot be observed with the available diagnostics.
- [ ] Unlock a co-op invitation from each tribe in turn. Verify actual strength,
  normal recovery and the exclusive legendary trophy on eligible victory.
  Repeat the result and reconnect after a disconnect to verify rewards are
  applied once. Exercise a loss and recovery without an unearned trophy.
- [ ] Check touch, legibility and responsiveness on both panels, including busy
  activities and night/sleep transitions where relevant. Confirm ordinary
  single-player saves, menus and OTA remain healthy.

## Sign-off

For each row or checkbox, record Ant/Cat results, evidence location, and any
failure or blocked condition. Record source inspection, host tests, compiled
firmware and hands-on observations separately. Keep `gp-tnp.6` open for missing
physical checks and track reproducible failures before requesting another
release. No release, provisioning, fault injection or device access is implied
by this checklist.
