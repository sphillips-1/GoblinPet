# Offline owner enrollment

The owner signs each device's public identity on a trusted offline computer.
The device generates and retains its own private key. The owner key is separate
from OTA credentials and never goes into firmware, Git, or a device.

## Prepare

Use Python 3.9 or later and install the dependency in a local virtual environment.
The requirements file is `scripts/requirements-rival-enroll.txt`. Keep the
owner key in an explicitly chosen private directory outside every Git checkout.
On Windows, restrict the directory's ACL to the owner before creating the key.
The tool requests mode 0600 on systems that support POSIX permissions.

```sh
python scripts/rival_enroll.py keygen --key /private/owner-p256.pem
```

The tool prompts for an encryption passphrase and refuses to overwrite an
existing file. Record the displayed public fingerprint through a trusted
channel. Back up the encrypted key and passphrase separately in secure storage.
Loss or compromise requires an owner-controlled trust recovery procedure.

## Enroll a device

On a physically controlled USB connection, issue `GV-ID1 BEGIN` to the device.
Save the returned single `GV-ID1 CSR <id> <seat> <public-key>` line in a file.
`READY` indicates an already enrolled device. Verify the physical device and
its Ant or Cat assignment independently before approving its fingerprint.
The CSR is a public identity declaration and does not itself prove possession.

```sh
python scripts/rival_enroll.py inspect --csr device.csr
python scripts/rival_enroll.py sign --key /private/owner-p256.pem --csr device.csr \
  --confirm-id 0123456789abcdef --confirm-seat ant \
  --confirm-fingerprint 0000000000000000000000000000000000000000000000000000000000000000 \
  --out ant-install.txt
```

Replace the example identity and fingerprint with the independently verified
values. Signing prompts for the owner passphrase. Send the generated public
`GV-ID1 INSTALL` line over the same trusted physical connection and require
`GV-ID1 READY`. Check the owner fingerprint and device assignment before
installing. The tool refuses to overwrite an existing output file.

The device requires an active Wi-Fi radio as an entropy source when generating
its key. Its private scalar is stored in the separate `gv-identity` NVS
namespace. This does not establish protection against physical flash extraction.
The provisioning interface refuses to replace an existing identity or trust
anchor. Owner-key rotation, revocation and recovery need a separately designed
procedure. Do not erase gameplay or OTA storage to recover an identity.

## Certificate format

The 142-byte certificate contains `GVC1`, the 8-byte big-endian device ID,
one seat byte (01 Ant, 02 Cat), a 65-byte uncompressed P-256 public point,
and the 64-byte ECDSA signature as big-endian r followed by s. The signature
uses SHA-256 over the first 78 bytes. The owner public point is supplied with
the install command. Initial trust installation requires a trusted physical
connection. Keep the owner key and passphrase away from device logs and
automated builds.
