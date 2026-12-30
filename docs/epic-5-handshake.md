# Rival Tribes handshake policy

This is a bounded, transport-independent handshake policy. It requires a
reviewed cryptographic adapter. The host tests use a deterministic mock and
do not validate cryptographic implementations or physical devices.

Each exchange owns one crypto context and one ephemeral P-256 key. The caller
provides complete, fixed-size 142-byte GVC1 certificates for both devices.
The certificate callback must verify the owner CA signature, validate the
P-256 public point and enforce the GVC1 format. The signing callback must use
the private key corresponding to the local certificate. ECDH must validate
the peer point and return the 32-byte P-256 shared secret. The random callback
must use a cryptographically secure source. SHA-256, HKDF-SHA256 and
HMAC-SHA256 must use vetted implementations. Callbacks return false on failure.
No private key or session key is sent over the radio.

## Messages

Each message starts with ASCII `GVHS`, version byte 1, type byte and
little-endian 16-bit total length. The next 16 bytes are initiator then
responder IDs in little-endian form. GVC1 stores the ID in big-endian form.
Public keys use 65-byte uncompressed SEC1. Nonces are 16 random bytes.
Certificate hashes and transcript hashes are 32-byte SHA-256 values.
Signatures are 64-byte fixed-width P-256 r||s values.

| Type | Bytes | Fields after common header and IDs |
| --- | --- | --- |
| 1 hello | 169 | Initiator nonce, initiator ephemeral public key, initiator and responder certificate hashes |
| 2 response | 249 | Initiator nonce, responder nonce, responder ephemeral public key, both certificate hashes, responder signature |
| 3 finish | 152 | Transcript hash, initiator signature, initiator confirmation tag |
| 4 acknowledgment | 88 | Transcript hash, responder confirmation tag |

The canonical transcript is ASCII `GV-RIVAL-HS1` followed by the two IDs,
the two nonces, the two ephemeral public keys and the two certificate hashes,
in initiator/responder order. Its SHA-256 is the transcript hash. Each signature
signs `SHA256(transcriptHash || roleByte)` (0x49 for
initiator, 0x52 for responder). The ECDH secret is the HKDF input key material,
the transcript hash is the salt, and ASCII `GV-RIVAL-HS1 directional keys`
is the info. The 128-byte output consists of initiator-to-responder application
key, responder-to-initiator application key, initiator confirmation key and
responder confirmation key, each 32 bytes. Confirmation is HMAC-SHA256 over
the transcript hash followed by the sender's role byte using its confirmation
key. The initiator verifies the response signature before deriving keys.
The responder verifies the finish signature and confirmation before emitting
the acknowledgment. The initiator verifies that acknowledgment before exposing
keys. The first eight bytes of each signed nonce, interpreted little-endian,
serve as the session policy's nonces and must be nonzero and distinct.

## Integration

Exchange certificates separately as untrusted public data. A 142-byte
certificate and each handshake message fit individually within the 250-byte
ESP-NOW v1 payload. The 249-byte response leaves one byte for transport
framing, so any larger radio header requires bounded fragmentation and
reassembly before calling the policy. Never concatenate certificates with
handshake packets. Bound reassembly size, count, lifetime and retry rate.
Select a peer and role explicitly, and rate-limit unauthenticated hello
processing. The responder can sign a fresh response to a replayed hello,
but a replayed finish cannot confirm a new transcript.

Call `expire` regularly for abandoned pending exchanges and `reset` when
ending a ready session. Invalid packets leave pending state intact and do
not extend the 15-second deadline. Expensive cryptographic attempts are
limited to four per second per exchange. A fatal local key-derivation
failure clears the exchange. A lost acknowledgment requires a fresh
exchange with new ephemeral keys and nonces. Export keys only
after `session` succeeds, then bind them to the certified peer and pass
verified envelopes through the separate session policy. The adapter must
erase exported keys when the session ends and must never log them.
The policy does not implement radio I/O, enrollment, revocation or secure
storage. The adapter and physical devices require separate validation.
