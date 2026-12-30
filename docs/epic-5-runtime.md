# LCD-2 Rival runtime

Multiplayer is disabled by default with `GOBLIN_MULTIPLAYER_ENABLED=0`.
Rivals and legacy Nearby are hidden, and new sessions are rejected. Local
combat, patrols and records remain available. To test multiplayer, explicitly
set `-DGOBLIN_MULTIPLAYER_ENABLED=1` in the intended firmware build profile.

Existing cooperative journals and serial counters are preserved. Rival radio
can run for authenticated recovery or late confirmations when a saved rally
or prior cooperative counter exists. New invitations remain unavailable while
the flag is off. A bound recovery may require the original peer to return or
multiplayer to be re-enabled. No save migration or credential reset is needed.

## Enabled runtime

The Ant/Cat loop starts Rival discovery only when the local tribe is activated,
the owner-certified identity and its revision reserve are valid, and the STA
is connected. King and the legacy game do not start Rival discovery. When
enabled, the Rival menu uses authenticated peer projections. The runtime caches
fresh authenticated projections in RAM for future consumers.

The existing radio owner handles ESP-NOW for both Nearby and Rival. Rival
broadcasts the public certificate every two seconds on the current STA
channel, publishes a read-only warband projection every second, and manages
at most two unicast peers plus broadcast. MAC addresses are routing hints.
Handshakes, identity checks and authenticated envelopes run on the loop task.
Portal use, Wi-Fi loss, channel changes, radio restart, OTA and artwork
maintenance invalidate session keys and cached remote snapshots. Discovery
retries after connectivity returns. Nearby retains its existing peer and
callback ownership. The wire data is authenticated, not encrypted.

Only changes to the public projection allocate a new durable revision.
Heartbeats reuse it. The independent revision reserve is created while a
newly certified USB identity is still pending, before committing the ready
identity. An interrupted enrollment can retry against the matching reserve.
Existing ready identities with missing, corrupt or mismatched reserves fail
closed and require owner-directed recovery and re-enrollment. Never recreate
a reserve for an identity that may have published. No automatic reset exists.

Public certificate advertisements and spoofable radio addresses can still
cause bounded pending work. Real channel coexistence, peer capacity,
connectivity, power interruption, memory use, OTA and physical device
behavior require separate acceptance. Synthetic firmware builds and host
simulations do not establish hardware acceptance.
