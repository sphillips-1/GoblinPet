# Authenticated Rival Tribes envelope

The v1 envelope is a 220-byte frame for an already authenticated session.
The codec accepts a 32-byte session key and a caller-provided vetted
HMAC-SHA256 function. It does not generate, store, exchange or provision keys.
The function must return false on cryptographic failure. There is no fallback
key. The key must be high entropy and specific to the authenticated session
and direction. The codec rejects an all-zero key.

| Offset | Bytes | Field |
| --- | --- | --- |
| 0 | 4 | ASCII `GVAE` |
| 4 | 2 | Envelope version, 1, little-endian |
| 6 | 2 | Total length, 220, little-endian |
| 8 | 8 | Sender tribe ID, little-endian |
| 16 | 8 | Recipient tribe ID, little-endian |
| 24 | 8 | Echo of recipient nonce, little-endian, zero for hello |
| 32 | 8 | Nonzero sender nonce, little-endian |
| 40 | 4 | Nonzero sequence, little-endian |
| 44 | 4 | Nonzero snapshot revision, little-endian |
| 48 | 140 | Complete v1 player snapshot |
| 188 | 32 | HMAC-SHA256 of bytes 0–187 |

The sender and revision must match the enclosed snapshot. Decoding requires
the expected certified sender and local recipient, exact size and version,
valid tag and a valid snapshot. Failure leaves outputs unchanged. Tag
comparison reads all bytes. The envelope authenticates data and does not
encrypt it. It does not provide replay protection on its own. Feed verified
frames to the bounded session policy, which checks fresh nonces, sequence,
revision and expiry before publishing a snapshot.

## Trust and key establishment boundary

The owner-controlled offline signing key authorizes individual device
identities. Devices receive a certificate binding their identity, label and
public key, and the owner CA public key through a trusted provisioning path.
Device private keys remain on their respective devices. The CA private key
must stay offline. Keep these keys separate from OTA and Wi-Fi credentials.
An unverified certificate or claimed ID never provisions a peer.

The proposed GVC1 certificate is 142 bytes. It contains the four-byte
`GVC1` marker, an eight-byte big-endian device ID, a one-byte seat label,
the 65-byte uncompressed SEC1 P-256 public key and a 64-byte ECDSA P-256
SHA-256 signature in fixed-width r||s form. The signature covers the first
78 bytes. The seat label is 0 for generic, 1 for Ant and 2 for Cat. Verify
the signature against the pinned owner public key before trusting the fields.
The certificate is public data and does not prove possession of the private
key by itself.

Before using this envelope, the transport must verify each peer certificate
against the pinned owner key, validate the public key and bind the certified
ID to its proof of possession. Establish fresh ephemeral ECDH keys with a
signed transcript covering the protocol domain/version, both identities and
certificate hashes, both ephemeral public keys and both fresh nonces. Bind
signatures to initiator/responder roles. Derive directional keys from the
validated ECDH secret with HKDF-SHA256, using the transcript hash as salt
and distinct direction-specific context labels. Require key confirmation
before accepting application frames. Reject replayed handshakes and
unsupported versions, and discard session keys on expiry or disconnect.
The adapter must use a reviewed implementation and enforce these requirements.

Provisioning, certificate verification, authenticated key agreement, radio
transport, key rotation/revocation and physical validation remain separate
work. The codec alone cannot establish trust in an identity.
