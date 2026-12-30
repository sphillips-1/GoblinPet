#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace rival_revision {
// Independent storage format. The high-water mark includes every reserved
// revision, even those never published before a reboot.
constexpr size_t recordSize = 24;
constexpr uint16_t version = 1;
enum class Read { Missing, Present, Error };
enum class State { Closed, Missing, Ready, Fault, Exhausted };

inline uint32_t get32(const uint8_t *p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline void put32(uint8_t *p, uint32_t n) {
  for (unsigned i=0;i<4;++i) p[i]=uint8_t(n >> (8*i));
}
inline uint32_t crc(const uint8_t *p, size_t n) {
  uint32_t c=UINT32_MAX;
  while (n--) {
    c ^= *p++;
    for (unsigned i=0;i<8;++i) c=(c>>1) ^ (0xedb88320u & (0u-(c&1u)));
  }
  return ~c;
}
inline uint64_t get64(const uint8_t *p) {
  return uint64_t(get32(p)) | uint64_t(get32(p+4)) << 32;
}
inline void encode(uint64_t identity, uint32_t high, uint8_t *out) {
  memset(out,0,recordSize); memcpy(out,"GVR1",4);
  out[4]=uint8_t(version); out[5]=uint8_t(version>>8);
  put32(out+8,uint32_t(identity)); put32(out+12,uint32_t(identity>>32));
  put32(out+16,high); put32(out+20,crc(out,20));
}
inline bool decode(const uint8_t *p, uint64_t identity, uint32_t &high) {
  if (!p || !identity || memcmp(p,"GVR1",4) || p[4]!=uint8_t(version) || p[5]!=uint8_t(version>>8) ||
      p[6] || p[7] || get64(p+8)!=identity || get32(p+20)!=crc(p,20)) return false;
  high=get32(p+16); return true;
}

// Store.read must reject incorrect lengths, and Store.write must commit the
// complete record atomically. Use exactly one allocator/writer per key.
template<class Store, uint32_t Block=64> class Allocator {
  static_assert(Block>0, "Revision reservation block must be nonzero");
  Store &store;
  State state_=State::Closed;
  uint64_t identity_=0;
  uint32_t high_=0, next_=0;

  bool persist(uint32_t high) {
    uint8_t record[recordSize], check[recordSize];
    encode(identity_,high,record);
    return store.write(record,sizeof record) &&
      store.read(check,sizeof check)==Read::Present && !memcmp(record,check,sizeof record);
  }
  bool fault() { state_=State::Fault; next_=0; return false; }
public:
  explicit Allocator(Store &s) : store(s) {}
  Allocator(const Allocator &)=delete;
  Allocator &operator=(const Allocator &)=delete;
  State state() const { return state_; }
  // Opening drops any unused in-memory reservation. A missing record is
  // never initialized automatically.
  State begin(uint64_t identity) {
    high_=next_=0; identity_=identity; state_=State::Fault;
    if (!identity_) return state_;
    uint8_t record[recordSize];
    Read r=store.read(record,sizeof record);
    if (r==Read::Missing) return state_=State::Missing;
    if (r!=Read::Present || !decode(record,identity_,high_)) return state_;
    return state_=high_==UINT32_MAX ? State::Exhausted : State::Ready;
  }
  // Only call for a newly enrolled identity that has never issued a
  // revision. Recreating a lost record for an existing identity is unsafe.
  bool createForNewIdentity() {
    uint8_t record[recordSize];
    if (state_!=State::Missing) return false;
    if (store.read(record,sizeof record)!=Read::Missing || !persist(0)) return fault();
    high_=next_=0; state_=State::Ready; return true;
  }
  // On failure, out is unchanged. A failed write/readback poisons the
  // allocator until begin() reloads the durable high-water mark.
  bool next(uint32_t &out) {
    if (state_!=State::Ready) return false;
    if (!next_) {
      if (high_==UINT32_MAX) { state_=State::Exhausted; return false; }
      uint32_t room=UINT32_MAX-high_;
      uint32_t count=room<Block ? room : Block;
      uint32_t end=high_+count;
      if (!persist(end)) return fault();
      next_=high_+1; high_=end;
    }
    uint32_t value=next_;
    next_=value==high_ ? 0 : value+1;
    out=value;
    return true;
  }
};
} // namespace rival_revision
