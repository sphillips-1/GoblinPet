#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace kingArtFormat {
// GKA1 stores a fixed-size Elite Orc portrait in big-endian RGB565.
constexpr unsigned width=28, height=24, frames=6, idleHeight=23, feet=24, center=14;
constexpr size_t headerSize=24, payloadSize=width*height*frames*2;
inline uint16_t le16(const uint8_t *p) { return p[0] | uint16_t(p[1])<<8; }
inline uint32_t le32(const uint8_t *p) { return uint32_t(le16(p)) | uint32_t(le16(p+2))<<16; }
inline bool validHeader(const uint8_t *p,size_t size) {
  return size==headerSize+payloadSize && !memcmp(p,"GKA1",4) &&
    le16(p+4)==width && le16(p+6)==height && le16(p+8)==frames &&
    le16(p+10)==idleHeight && le16(p+12)==feet && le16(p+14)==center && le32(p+16)==180;
}
inline uint32_t crcUpdate(uint32_t crc,const uint8_t *p,size_t n) {
  while(n--) {
    crc^=*p++;
    for(unsigned i=0;i<8;++i) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
  }
  return crc;
}
}
