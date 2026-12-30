# Rival snapshot revision reservations

The revision allocator is independent of gameplay, identity and save formats.
It stores a high-water mark for one certified device ID under NVS namespace
`gv-rival-rev`, key `reserve-v1`. The 24-byte v1 record contains `GVR1`,
16-bit version, two zero reserved bytes, 64-bit device ID, 32-bit high-water
mark and CRC-32/ISO-HDLC of the first 20 bytes. Integers are little-endian.
The certified ID is a public identifier. CRC detects accidental corruption.

Call `begin(certifiedId)` at boot. A missing record is never initialized
automatically. Only the trusted enrollment path for a newly created identity
that has never issued a revision may call `createForNewIdentity()` after
`begin` reports Missing. A missing record for an existing identity, an ID
mismatch, a corrupt/unknown record or an I/O error blocks publication.
Recovery or identity rotation requires a separately authorized procedure.
Do not clear or recreate the record for an existing identity.

The default reservation is 64 revisions. Before issuing the first value of
each block, the allocator commits the block's inclusive end and verifies
readback. A failed write or readback issues nothing and faults the allocator
until it reloads. On reboot, all previously reserved values are skipped.
The final block is shortened at UINT32_MAX, and exhaustion fails closed.
Use a single serialized allocator owner for this NVS key.

Allocate a revision when publishing a changed snapshot. Reuse the same
revision for identical heartbeat snapshots. Revisions must never wrap.
The NVS adapter commits one blob and the allocator verifies it before use.
The design relies on NVS's power-loss recovery and durable commit guarantees.
CRC cannot detect a deliberate rollback of an old valid NVS record or
storage cloning. Physical power-loss and endurance validation remain open.
