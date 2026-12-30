# Rival Tribes radio transport foundation

ESP-NOW has one receive callback. `radio_transport` owns it and routes the
existing Nearby packets to their original latest-packet queue. Rival datagrams
use a separate bounded queue. The callback only classifies and copies data.
The Arduino loop must poll and authenticate Rival packets before using them.
MAC addresses are routing hints and confer no identity or trust.

The radio follows the current Wi-Fi station channel. Devices must share a
channel. It never forces a channel or changes Wi-Fi credentials. When network
recovery restarts Wi-Fi, the owner stops ESP-NOW and increments a generation
counter. Future Rival sessions must invalidate keys and restart when that
counter or the channel changes. The existing Nearby path retries initialization.

No Rival discovery or gameplay is enabled by this foundation. The future
coordinator must bound peers and retries, verify owner-signed certificates,
complete mutual authentication and reject stale snapshots. Physical RF and
OTA coexistence remain unverified.
